#include "../../platform/sdl3/audio_volume_preference_store.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>

using hills_and_rivers::platform::sdl3::Sdl3AudioVolumePreferenceStore;
using hills_and_rivers::platform::sdl3::Sdl3CommonConfigPreferences;

namespace {

bool expect(bool value, const char* message) {
    if (!value) std::cerr << "[FAIL] " << message << '\n';
    return value;
}

} // namespace

int main() {
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() /
        "hnr-common-config-preference-test";
    std::error_code error{};
    std::filesystem::remove_all(directory, error);

    Sdl3AudioVolumePreferenceStore store(directory);
    if (!expect(!store.loadPreferences().has_value(),
                "missing preference file returns no stored settings")) {
        return 1;
    }

    Sdl3CommonConfigPreferences settings{};
    settings.volume = 0.75F;
    settings.bgmEnabled = false;
    settings.soundEffectsEnabled = true;
    settings.fixOrientation = false;
    if (!expect(store.savePreferences(settings),
                "all CommonConfig preferences save atomically")) {
        std::filesystem::remove_all(directory, error);
        return 1;
    }

    const auto loaded = store.loadPreferences();
    if (!expect(loaded.has_value(), "version-2 preferences load") ||
        !expect(std::abs(loaded->volume - 0.75F) < 0.0001F,
                "saved shared volume is restored") ||
        !expect(!loaded->bgmEnabled && loaded->soundEffectsEnabled,
                "BGM and SE toggles are restored independently") ||
        !expect(!loaded->fixOrientation,
                "the mobile orientation preference is retained")) {
        std::filesystem::remove_all(directory, error);
        return 1;
    }

    if (!expect(store.save(0.35F),
                "legacy volume-only save remains supported")) {
        std::filesystem::remove_all(directory, error);
        return 1;
    }
    const auto volumeUpdated = store.loadPreferences();
    if (!expect(volumeUpdated.has_value() &&
                std::abs(volumeUpdated->volume - 0.35F) < 0.0001F,
                "volume-only save updates the volume") ||
        !expect(!volumeUpdated->bgmEnabled &&
                volumeUpdated->soundEffectsEnabled &&
                !volumeUpdated->fixOrientation,
                "volume-only save preserves BGM/SE preferences")) {
        std::filesystem::remove_all(directory, error);
        return 1;
    }

    const auto path = store.preferenceFilePath();
    if (!expect(path.has_value(), "explicit preference directory resolves")) {
        std::filesystem::remove_all(directory, error);
        return 1;
    }
    {
        std::ofstream legacy(*path, std::ios::binary | std::ios::trunc);
        legacy << "version=1\nvolume=0.25\n";
    }
    const auto legacyLoaded = store.loadPreferences();
    if (!expect(legacyLoaded.has_value() &&
                std::abs(legacyLoaded->volume - 0.25F) < 0.0001F,
                "version-1 volume preferences remain readable") ||
        !expect(legacyLoaded->bgmEnabled &&
                legacyLoaded->soundEffectsEnabled &&
                legacyLoaded->fixOrientation,
                "version-1 files receive original CommonConfig defaults")) {
        std::filesystem::remove_all(directory, error);
        return 1;
    }

    {
        std::ofstream malformed(*path, std::ios::binary | std::ios::trunc);
        malformed << "version=2\nvolume=0.5\nbgm=1\nbgm=0\nse=1\nfix_orientation=1\n";
    }
    const bool rejectsDuplicate = !store.loadPreferences().has_value();
    std::filesystem::remove_all(directory, error);
    return expect(rejectsDuplicate,
                  "duplicate CommonConfig keys are rejected") ? 0 : 1;
}
