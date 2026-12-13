#pragma once

// SDL3 platform persistence for the platform-neutral SaveData::Skip codec.
// The native NSUserDefaults key is stored under SDL_GetPrefPath() as a single
// replaceable blob. Core headers remain free of SDL and filesystem APIs.

#include "../../core/script/save_data_skip_persistence_host.hpp"
#include "../../core/engine/game_engine_runtime.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace hills_and_rivers::platform::sdl3 {

class Sdl3SaveDataSkipFileStore final : public script::SaveDataSkipBlobStore {
public:
    // An explicit root is useful for tests and embedders. An empty root uses
    // SDL_GetPrefPath("metastigma-translations", "HillsAndRiversRemain").
    explicit Sdl3SaveDataSkipFileStore(
        std::filesystem::path rootDirectory = {}) noexcept
        : rootDirectory_(std::move(rootDirectory)) {}

    [[nodiscard]] script::SaveDataSkipBlobReadResult readBlob(
        const char* key) override {
        const auto path = pathForKey(key);
        if (!path.has_value()) return {};

        std::error_code error{};
        const bool exists = std::filesystem::exists(*path, error);
        if (error) return {};
        if (!exists) {
            return {script::SaveDataSkipBlobReadStatus::not_found, {}};
        }

        const std::uintmax_t size = std::filesystem::file_size(*path, error);
        if (error || size > kMaximumPreferenceBlobBytes) return {};

        std::ifstream input(*path, std::ios::binary);
        if (!input.is_open()) return {};

        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        if (!bytes.empty()) {
            input.read(reinterpret_cast<char*>(bytes.data()),
                       static_cast<std::streamsize>(bytes.size()));
            if (!input ||
                static_cast<std::size_t>(input.gcount()) != bytes.size()) {
                return {};
            }
        }
        return {script::SaveDataSkipBlobReadStatus::found, std::move(bytes)};
    }

    [[nodiscard]] bool writeAndSynchronize(
        const char* key,
        const std::uint8_t* bytes,
        std::size_t byteCount) override {
        if (bytes == nullptr ||
            byteCount != game::kSaveDataSkipPayloadByteCount) {
            return false;
        }
        const auto path = pathForKey(key);
        if (!path.has_value()) return false;

        std::error_code error{};
        std::filesystem::create_directories(path->parent_path(), error);
        if (error) return false;

        std::filesystem::path temporary = *path;
        temporary += ".tmp";
        {
            std::ofstream output(
                temporary, std::ios::binary | std::ios::trunc);
            if (!output.is_open()) return false;
            output.write(reinterpret_cast<const char*>(bytes),
                         static_cast<std::streamsize>(byteCount));
            output.flush();
            if (!output) {
                output.close();
                std::filesystem::remove(temporary, error);
                return false;
            }
            output.close();
            if (!output) {
                std::filesystem::remove(temporary, error);
                return false;
            }
        }

        if (!synchronizeFile(temporary)) {
            std::filesystem::remove(temporary, error);
            return false;
        }
        if (!replaceFile(temporary, *path)) {
            std::filesystem::remove(temporary, error);
            return false;
        }
        synchronizeDirectory(path->parent_path());
        return true;
    }

private:
    static constexpr std::uintmax_t kMaximumPreferenceBlobBytes = 64u * 1024u;

    [[nodiscard]] std::optional<std::filesystem::path> pathForKey(
        const char* key) const {
        if (key == nullptr ||
            std::string(key) != game::kSaveDataSkipPreferenceKey) {
            return std::nullopt;
        }
        if (!rootDirectory_.empty()) {
            return rootDirectory_ / game::kSaveDataSkipPreferenceKey;
        }

        char* preferencePath = SDL_GetPrefPath(
            "metastigma-translations", "HillsAndRiversRemain");
        if (preferencePath == nullptr) return std::nullopt;
        std::filesystem::path root(preferencePath);
        SDL_free(preferencePath);
        return root / game::kSaveDataSkipPreferenceKey;
    }

    [[nodiscard]] static bool synchronizeFile(
        const std::filesystem::path& path) noexcept {
#if defined(_WIN32)
        const int descriptor = _wopen(
            path.c_str(), _O_RDONLY | _O_BINARY);
        if (descriptor < 0) return false;
        const int result = _commit(descriptor);
        const int closeResult = _close(descriptor);
        return result == 0 && closeResult == 0;
#else
        const int descriptor = ::open(path.c_str(), O_RDONLY);
        if (descriptor < 0) return false;
        const int result = ::fsync(descriptor);
        const int closeResult = ::close(descriptor);
        return result == 0 && closeResult == 0;
#endif
    }

    [[nodiscard]] static bool replaceFile(
        const std::filesystem::path& temporary,
        const std::filesystem::path& destination) noexcept {
#if defined(_WIN32)
        return MoveFileExW(
            temporary.c_str(),
            destination.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
        return ::rename(temporary.c_str(), destination.c_str()) == 0;
#endif
    }

    static void synchronizeDirectory(
        const std::filesystem::path& directory) noexcept {
#if !defined(_WIN32)
        const int descriptor = ::open(directory.c_str(), O_RDONLY | O_DIRECTORY);
        if (descriptor >= 0) {
            (void)::fsync(descriptor);
            (void)::close(descriptor);
        }
#else
        (void)directory;
#endif
    }

    std::filesystem::path rootDirectory_{};
};

class Sdl3SaveDataSkipServices {
public:
    explicit Sdl3SaveDataSkipServices(
        std::filesystem::path rootDirectory = {}) noexcept
        : store_(std::move(rootDirectory)),
          persistence_(store_) {}

    [[nodiscard]] script::SaveDataSkipLoadStatus load() {
        return persistence_.load();
    }

    // Startup helper: load the combined native blob, then bind both the
    // EventCtrl persistence callback and the initial EventFlag words that
    // GameApplication copies into its first Script snapshot.
    [[nodiscard]] script::SaveDataSkipLoadStatus loadAndBind(
        engine::GameEngineHost& gameHost) {
        const auto status = persistence_.load();
        if (status == script::SaveDataSkipLoadStatus::loaded ||
            status == script::SaveDataSkipLoadStatus::defaults_used) {
            events::EventFlagState initialFlags{};
            initialFlags.group2 = persistence_.snapshot().group2Words;
            gameHost.bindScriptEventFlagPersistenceHost(
                &persistence_, initialFlags);
        } else {
            gameHost.bindScriptEventFlagPersistenceHost(nullptr, std::nullopt);
        }
        return status;
    }

    [[nodiscard]] script::SaveDataSkipPersistenceHost&
    persistenceHost() noexcept {
        return persistence_;
    }

    [[nodiscard]] const script::SaveDataSkipPersistenceHost&
    persistenceHost() const noexcept {
        return persistence_;
    }

private:
    Sdl3SaveDataSkipFileStore store_;
    script::SaveDataSkipPersistenceHost persistence_;
};

} // namespace hills_and_rivers::platform::sdl3

