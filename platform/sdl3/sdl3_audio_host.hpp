#pragma once

#include "../../core/resources/native_sound_effect_catalog.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace hills_and_rivers::platform::sdl3 {

// Owns optional SDL3 playback for native one-shot SoundEffect requests.
// WAV files are opened directly from the game resource root beside the EXE;
// this class has no archive/container code or search path outside that root.
class Sdl3AudioHost final {
public:
    Sdl3AudioHost() = default;
    Sdl3AudioHost(const Sdl3AudioHost&) = delete;
    Sdl3AudioHost& operator=(const Sdl3AudioHost&) = delete;

    ~Sdl3AudioHost() { shutdown(); }

    [[nodiscard]] bool initialize(
        const std::filesystem::path& gameResourceRoot) {
        const auto normalizedRoot = gameResourceRoot.lexically_normal();
        if (device_ != 0u && resourceRoot_ == normalizedRoot) return true;

        shutdown();
        lastError_.clear();
        if (normalizedRoot.empty()) {
            status_ = "Native WAV playback has no game resource root.";
            lastError_ = status_;
            return false;
        }
        resourceRoot_ = normalizedRoot;

        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            lastError_ = SDL_GetError();
            status_ = "SDL audio initialization failed: " + lastError_;
            return false;
        }
        audioSubsystemInitialized_ = true;

        // SDL mixes every bound stream into the same default playback device.
        device_ = SDL_OpenAudioDevice(
            SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
        if (device_ == 0u) {
            const std::string openError = SDL_GetError();
            shutdown();
            lastError_ = openError;
            status_ = "SDL playback device could not be opened: " + lastError_;
            return false;
        }

        status_ = "Native WAV playback ready; loose effects resolve from " +
            resourceRoot_.u8string();
        return true;
    }

    [[nodiscard]] bool playSoundEffect(std::int32_t managerIndex) {
        if (device_ == 0u) {
            if (lastError_.empty()) {
                lastError_ = "SDL audio playback is not initialized.";
            }
            return false;
        }

        const std::string_view filename =
            resources::nativeSoundEffectWavFilename(managerIndex);
        if (filename.empty()) {
            lastError_ = "Unsupported native SoundEffect index " +
                std::to_string(managerIndex) + ".";
            return false;
        }

        const std::size_t sampleIndex =
            static_cast<std::size_t>(managerIndex);
        DecodedSound& sample = decodedSounds_[sampleIndex];
        if (!sample.loaded && !loadSound(filename, sample)) {
            return false;
        }
        if (sample.pcm.empty() ||
            sample.pcm.size() >
                static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            lastError_ = "WAV payload is empty or too large for SDL audio input.";
            return false;
        }

        reapFinishedVoices();
        if (activeVoices_.size() >= kMaximumActiveVoices) {
            // Bound transient streams during unusually dense battle effects.
            SDL_DestroyAudioStream(activeVoices_.front());
            activeVoices_.erase(activeVoices_.begin());
        }

        SDL_AudioStream* stream =
            SDL_CreateAudioStream(&sample.format, nullptr);
        if (stream == nullptr) {
            lastError_ = SDL_GetError();
            return false;
        }
        if (!SDL_BindAudioStream(device_, stream)) {
            lastError_ = SDL_GetError();
            SDL_DestroyAudioStream(stream);
            return false;
        }

        const int byteCount = static_cast<int>(sample.pcm.size());
        if (!SDL_PutAudioStreamData(
                stream, sample.pcm.data(), byteCount) ||
            !SDL_FlushAudioStream(stream)) {
            lastError_ = SDL_GetError();
            SDL_DestroyAudioStream(stream);
            return false;
        }

        try {
            activeVoices_.push_back(stream);
        } catch (...) {
            SDL_DestroyAudioStream(stream);
            lastError_ = "Could not retain the active SDL audio stream.";
            return false;
        }

        lastError_.clear();
        return true;
    }

    void shutdown() noexcept {
        const bool audioSubsystemIsAlive =
            (SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) != 0u;
        if (audioSubsystemIsAlive) {
            for (SDL_AudioStream* stream : activeVoices_) {
                if (stream != nullptr) SDL_DestroyAudioStream(stream);
            }
            if (device_ != 0u) SDL_CloseAudioDevice(device_);
            if (audioSubsystemInitialized_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
        }
        // SDL_Quit() may already have torn down SDL's default-auto-cleaned
        // streams. In that case only forget the stale handles; never call SDL
        // with handles invalidated by the application shutdown.
        activeVoices_.clear();
        decodedSounds_ = {};
        device_ = 0u;
        audioSubsystemInitialized_ = false;
        resourceRoot_.clear();
        status_ = "Native WAV playback is stopped.";
    }

    [[nodiscard]] bool ready() const noexcept { return device_ != 0u; }
    [[nodiscard]] const std::string& status() const noexcept { return status_; }
    [[nodiscard]] const std::string& lastError() const noexcept {
        return lastError_;
    }

private:
    struct DecodedSound {
        SDL_AudioSpec format{};
        std::vector<Uint8> pcm{};
        bool loaded{false};
    };

    static constexpr std::size_t kMaximumActiveVoices = 32u;

    [[nodiscard]] bool loadSound(
        std::string_view filename,
        DecodedSound& output) {
        const std::filesystem::path path =
            resourceRoot_ / std::string(filename);
        const std::string utf8Path = path.u8string();

        SDL_AudioSpec format{};
        Uint8* loadedBytes = nullptr;
        Uint32 loadedLength = 0u;
        if (!SDL_LoadWAV(
                utf8Path.c_str(), &format, &loadedBytes, &loadedLength)) {
            lastError_ = "Could not load " + utf8Path + ": " + SDL_GetError();
            return false;
        }
        if (loadedBytes == nullptr || loadedLength == 0u) {
            if (loadedBytes != nullptr) SDL_free(loadedBytes);
            lastError_ = "WAV file contains no PCM data: " + utf8Path;
            return false;
        }

        try {
            output.pcm.assign(
                loadedBytes, loadedBytes + static_cast<std::size_t>(loadedLength));
        } catch (...) {
            SDL_free(loadedBytes);
            lastError_ = "Could not cache WAV data: " + utf8Path;
            return false;
        }
        SDL_free(loadedBytes);
        output.format = format;
        output.loaded = true;
        return true;
    }

    void reapFinishedVoices() noexcept {
        auto voice = activeVoices_.begin();
        while (voice != activeVoices_.end()) {
            const int queued = SDL_GetAudioStreamQueued(*voice);
            const int available = SDL_GetAudioStreamAvailable(*voice);
            if (queued == 0 && available == 0) {
                SDL_DestroyAudioStream(*voice);
                voice = activeVoices_.erase(voice);
            } else {
                ++voice;
            }
        }
    }

    SDL_AudioDeviceID device_{0u};
    bool audioSubsystemInitialized_{false};
    std::filesystem::path resourceRoot_{};
    std::array<DecodedSound, resources::kNativeSoundEffectWavFiles.size()>
        decodedSounds_{};
    std::vector<SDL_AudioStream*> activeVoices_{};
    std::string status_{"Native WAV playback is not initialized."};
    std::string lastError_{};
};

} // namespace hills_and_rivers::platform::sdl3
