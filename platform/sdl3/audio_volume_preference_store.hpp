#pragma once

// User-specific persistence for native CommonConfig preferences.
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

struct Sdl3CommonConfigPreferences {
    float volume{resources::kNativeCommonAudioVolumeDefault};
    bool bgmEnabled{true};
    bool soundEffectsEnabled{true};
    // This is a mobile device-orientation preference. Windows remains
    // landscape, but we retain the stored field for CommonConfig parity.
    bool fixOrientation{true};
};

class Sdl3AudioVolumePreferenceStore final {
public:
    explicit Sdl3AudioVolumePreferenceStore(
        std::filesystem::path preferenceDirectory = {}) noexcept
        : preferenceDirectory_(std::move(preferenceDirectory)) {}

    [[nodiscard]] std::optional<Sdl3CommonConfigPreferences>
    loadPreferences() const {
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

        int version = 0;
        bool versionSeen = false;
        bool volumeSeen = false;
        bool bgmSeen = false;
        bool seSeen = false;
        bool orientationSeen = false;
        Sdl3CommonConfigPreferences preferences{};
        std::string line;
        while (std::getline(input, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            if (line == "version=1" || line == "version=2") {
                if (versionSeen) return std::nullopt;
                versionSeen = true;
                version = line.back() - '0';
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
                preferences.volume = parsed;
                volumeSeen = true;
                continue;
            }

            const auto parseBoolean = [&line](
                const char* prefix, bool& seen, bool& value) {
                const std::string key(prefix);
                if (line.rfind(key, 0) != 0) return 0;
                if (seen) return -1;
                const std::string raw = line.substr(key.size());
                if (raw != "0" && raw != "1") return -1;
                value = raw == "1";
                seen = true;
                return 1;
            };
            const int bgmField = parseBoolean(
                "bgm=", bgmSeen, preferences.bgmEnabled);
            const int seField = parseBoolean(
                "se=", seSeen, preferences.soundEffectsEnabled);
            const int orientationField = parseBoolean(
                "fix_orientation=", orientationSeen,
                preferences.fixOrientation);
            if (bgmField < 0 || seField < 0 || orientationField < 0) {
                return std::nullopt;
            }
            if (bgmField > 0 || seField > 0 || orientationField > 0) {
                continue;
            }
            return std::nullopt;
        }

        if (!input.eof() || !versionSeen || !volumeSeen) {
            return std::nullopt;
        }
        // Version 1 was the original volume-only preference file.
        // Missing switches therefore retain the native constructor defaults.
        if (version == 2 &&
            (!bgmSeen || !seSeen || !orientationSeen)) {
            return std::nullopt;
        }
        return preferences;
    }

    [[nodiscard]] std::optional<float> load() const {
        const auto preferences = loadPreferences();
        if (!preferences.has_value()) return std::nullopt;
        return preferences->volume;
    }

    [[nodiscard]] bool save(float volume) const {
        Sdl3CommonConfigPreferences preferences =
            loadPreferences().value_or(Sdl3CommonConfigPreferences{});
        preferences.volume =
            resources::clampNativeCommonAudioVolume(volume);
        return savePreferences(preferences);
    }

    [[nodiscard]] bool savePreferences(
        Sdl3CommonConfigPreferences preferences) const {
        const auto path = preferenceFilePath();
        if (!path.has_value()) return false;
        preferences.volume =
            resources::clampNativeCommonAudioVolume(preferences.volume);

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
                   << "version=2\n"
                   << "volume=" << std::setprecision(
                       std::numeric_limits<float>::max_digits10)
                   << preferences.volume << '\n'
                   << "bgm=" << (preferences.bgmEnabled ? 1 : 0) << '\n'
                   << "se=" << (preferences.soundEffectsEnabled ? 1 : 0) << '\n'
                   << "fix_orientation="
                   << (preferences.fixOrientation ? 1 : 0) << '\n';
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
