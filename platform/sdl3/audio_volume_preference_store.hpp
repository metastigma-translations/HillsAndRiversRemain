#pragma once

// User-specific persistence for the shared native CommonConfig audio volume.
// Game resources are never read from this preference directory.
#include "../../core/resources/native_audio_volume.hpp"

#include <SDL3/SDL.h>

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace hills_and_rivers::platform::sdl3 {

class Sdl3AudioVolumePreferenceStore final {
public:
    explicit Sdl3AudioVolumePreferenceStore(
        std::filesystem::path preferenceDirectory = {}) noexcept
        : preferenceDirectory_(std::move(preferenceDirectory)) {}

    [[nodiscard]] std::optional<float> load() const {
        const auto path = preferenceFilePath();
        if (!path.has_value()) return std::nullopt;

        std::error_code error{};
        const bool exists = std::filesystem::exists(*path, error);
        if (error || !exists) return std::nullopt;
        const std::uintmax_t size = std::filesystem::file_size(*path, error);
        if (error || size > kMaximumPreferenceFileBytes) {
            return std::nullopt;
        }

        std::ifstream input(*path, std::ios::binary);
        if (!input.is_open()) return std::nullopt;

        bool versionSeen = false;
        bool volumeSeen = false;
        std::optional<float> volume;
        std::string line;
        while (std::getline(input, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            if (line == "version=1") {
                if (versionSeen) return std::nullopt;
                versionSeen = true;
                continue;
            }
            constexpr char kVolumePrefix[] = "volume=";
            if (line.rfind(kVolumePrefix, 0) == 0) {
                if (volumeSeen) return std::nullopt;
                const char* valueStart = line.c_str() +
                    (sizeof(kVolumePrefix) - 1u);
                errno = 0;
                char* end = nullptr;
                const float parsed = std::strtof(valueStart, &end);
                if (errno == ERANGE || end == valueStart ||
                    end == nullptr || *end != '\0' ||
                    !std::isfinite(parsed) ||
                    parsed < 0.0F || parsed > 1.0F) {
                    return std::nullopt;
                }
                volume = parsed;
                volumeSeen = true;
            }
        }
        if (!input.eof() || !versionSeen || !volumeSeen) {
            return std::nullopt;
        }
        return volume;
    }

    [[nodiscard]] bool save(float volume) const {
        const auto path = preferenceFilePath();
        if (!path.has_value()) return false;
        const float clamped =
            resources::clampNativeCommonAudioVolume(volume);

        std::error_code error{};
        std::filesystem::create_directories(path->parent_path(), error);
        if (error) return false;

        std::filesystem::path temporary = *path;
        temporary += ".tmp";
        {
            std::ofstream output(
                temporary, std::ios::binary | std::ios::trunc);
            if (!output.is_open()) return false;
            output << "# Hills and Rivers Remain user preferences\n"
                   << "version=1\n"
                   << "volume=" << std::setprecision(
                       std::numeric_limits<float>::max_digits10)
                   << clamped << '\n';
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

        if (!synchronizeFile(temporary) ||
            !replaceFile(temporary, *path)) {
            std::filesystem::remove(temporary, error);
            return false;
        }
        synchronizeDirectory(path->parent_path());
        return true;
    }

    [[nodiscard]] std::optional<std::filesystem::path>
    preferenceFilePath() const {
        if (!preferenceDirectory_.empty()) {
            return preferenceDirectory_ / kPreferenceFileName;
        }

        char* preferencePath = SDL_GetPrefPath(
            "metastigma-translations", "HillsAndRiversRemain");
        if (preferencePath == nullptr) return std::nullopt;
        std::filesystem::path directory(preferencePath);
        SDL_free(preferencePath);
        return directory / kPreferenceFileName;
    }

    static constexpr const char* kPreferenceFileName =
        "audio-volume.ini";

private:
    static constexpr std::uintmax_t kMaximumPreferenceFileBytes = 1024u;

    [[nodiscard]] static bool synchronizeFile(
        const std::filesystem::path& path) noexcept {
#if defined(_WIN32)
        const int descriptor = _wopen(
            path.c_str(), _O_RDWR | _O_BINARY);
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

    std::filesystem::path preferenceDirectory_{};
};

} // namespace hills_and_rivers::platform::sdl3
