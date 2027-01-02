#pragma once

#include "../../core/resources/native_sound_effect_catalog.hpp"
#include "../../core/resources/native_background_music_catalog.hpp"
#include "../../core/resources/native_audio_volume.hpp"
#include "windows_m4a_decoder.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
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

    [[nodiscard]] bool setNativeVolume(float volume) noexcept {
        nativeVolume_ =
            resources::clampNativeCommonAudioVolume(volume);
        return applyAudioGains();
    }

    [[nodiscard]] bool setBackgroundMusicEnabled(bool enabled) noexcept {
        bgmEnabled_ = enabled;
        return applyAudioGains();
    }

    [[nodiscard]] bool setSoundEffectsEnabled(bool enabled) noexcept {
        soundEffectsEnabled_ = enabled;
        return applyAudioGains();
    }

    [[nodiscard]] bool backgroundMusicEnabled() const noexcept {
        return bgmEnabled_;
    }

    [[nodiscard]] bool soundEffectsEnabled() const noexcept {
        return soundEffectsEnabled_;
    }

    [[nodiscard]] float nativeVolume() const noexcept {
        return nativeVolume_;
    }

    [[nodiscard]] bool playBackgroundMusic(std::int32_t trackIndex) {
        if (device_ == 0u) {
            lastError_ = "SDL audio playback is not initialized.";
            return false;
        }
        const std::string_view basename =
            resources::nativeBackgroundMusicFilename(trackIndex);
        if (basename.empty()) {
            lastError_ = "Unsupported native BGM track " +
                std::to_string(trackIndex) + ".";
            return false;
        }
#if defined(_WIN32)
        stopBackgroundMusic();
        if (!m4aDecoder_.initialize(lastError_)) return false;
        const std::filesystem::path m4aPath =
            resourceRoot_ / (std::string(basename) + ".m4a");
        DecodedM4aPcm decoded{};
        if (!m4aDecoder_.decode(m4aPath, decoded, lastError_)) {
            m4aDecoder_.shutdown();
            return false;
        }
        m4aDecoder_.shutdown();
        bgmFormat_ = decoded.format;
        bgmPcm_ = std::move(decoded.bytes);
        bgmPcmOffset_ = 0u;

        bgmStream_ = SDL_CreateAudioStream(&bgmFormat_, nullptr);
        if (bgmStream_ == nullptr) {
            lastError_ = "Could not create SDL BGM stream: " +
                std::string(SDL_GetError());
            bgmPcm_.clear();
            return false;
        }
        if (!SDL_SetAudioStreamGain(
                bgmStream_, bgmEnabled_ ? nativeVolume_ : 0.0F)) {
            lastError_ = "Could not set native BGM volume: " +
                std::string(SDL_GetError());
            SDL_DestroyAudioStream(bgmStream_);
            bgmStream_ = nullptr;
            bgmPcm_.clear();
            return false;
        }
        if (!SDL_BindAudioStream(device_, bgmStream_)) {
            lastError_ = "Could not bind SDL BGM stream: " +
                std::string(SDL_GetError());
            SDL_DestroyAudioStream(bgmStream_);
            bgmStream_ = nullptr;
            bgmPcm_.clear();
            return false;
        }
        bgmTrackIndex_ = trackIndex;
        if (!fillBackgroundMusicQueue()) {
            stopBackgroundMusic();
            return false;
        }
        lastError_.clear();
        return true;
#else
        (void)basename;
        lastError_ = "Native .m4a playback is unavailable on this platform.";
        return false;
#endif
    }

    void updateBackgroundMusic() noexcept {
#if defined(_WIN32)
        if (bgmStream_ != nullptr && !fillBackgroundMusicQueue()) {
            stopBackgroundMusic();
        }
#endif
    }

    void stopBackgroundMusic() noexcept {
        if (bgmStream_ != nullptr) {
            SDL_DestroyAudioStream(bgmStream_);
            bgmStream_ = nullptr;
        }
        bgmPcm_.clear();
        bgmPcmOffset_ = 0u;
        bgmTrackIndex_.reset();
        bgmFormat_ = {};
    }

    [[nodiscard]] std::optional<std::int32_t>
    backgroundMusicTrack() const noexcept {
        return bgmTrackIndex_;
    }

    [[nodiscard]] bool backgroundMusicPlaying() const noexcept {
        return bgmStream_ != nullptr;
    }

    [[nodiscard]] bool playSoundEffect(std::int32_t managerIndex) {
        if (!soundEffectsEnabled_) return true;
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
        if (!SDL_SetAudioStreamGain(
                stream, soundEffectsEnabled_ ? nativeVolume_ : 0.0F)) {
            lastError_ = SDL_GetError();
            SDL_DestroyAudioStream(stream);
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
            stopBackgroundMusic();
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
        bgmStream_ = nullptr;
        bgmPcm_.clear();
        bgmPcmOffset_ = 0u;
        bgmTrackIndex_.reset();
        bgmFormat_ = {};
        m4aDecoder_.shutdown();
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
    [[nodiscard]] bool applyAudioGains() noexcept {
        bool applied = true;
        if (bgmStream_ != nullptr &&
            !SDL_SetAudioStreamGain(
                bgmStream_, bgmEnabled_ ? nativeVolume_ : 0.0F)) {
            lastError_ = "Could not set native BGM volume: " +
                std::string(SDL_GetError());
            applied = false;
        }
        for (SDL_AudioStream* stream : activeVoices_) {
            if (stream != nullptr &&
                !SDL_SetAudioStreamGain(
                    stream, soundEffectsEnabled_ ? nativeVolume_ : 0.0F)) {
                lastError_ = "Could not set native SE volume: " +
                    std::string(SDL_GetError());
                applied = false;
            }
        }
        return applied;
    }

    [[nodiscard]] bool fillBackgroundMusicQueue() noexcept {
#if defined(_WIN32)
        if (bgmStream_ == nullptr || bgmPcm_.empty()) return false;
        const std::size_t frameBytes =
            static_cast<std::size_t>(bgmFormat_.channels) *
            sizeof(std::int16_t);
        const std::size_t bytesPerSecond =
            static_cast<std::size_t>(bgmFormat_.freq) * frameBytes;
        if (bytesPerSecond == 0u) return false;

        constexpr std::size_t kQueuedAudioSeconds = 4u;
        constexpr std::size_t kChunkBytes = 64u * 1024u;
        // Keep every input write on a complete PCM frame boundary. This
        // matters for multichannel tracks whose block alignment does not
        // divide 64 KiB evenly.
        const std::size_t alignedChunkBytes =
            kChunkBytes - (kChunkBytes % frameBytes);
        const std::size_t targetQueuedBytes =
            bytesPerSecond * kQueuedAudioSeconds;
        int queued = SDL_GetAudioStreamQueued(bgmStream_);
        if (queued < 0) {
            lastError_ = SDL_GetError();
            return false;
        }
        while (static_cast<std::size_t>(queued) < targetQueuedBytes) {
            if (bgmPcmOffset_ >= bgmPcm_.size()) bgmPcmOffset_ = 0u;
            const std::size_t remaining = bgmPcm_.size() - bgmPcmOffset_;
            const std::size_t amount = std::min({
                remaining, alignedChunkBytes,
                targetQueuedBytes - static_cast<std::size_t>(queued)});
            if (amount == 0u ||
                amount > static_cast<std::size_t>(
                    std::numeric_limits<int>::max())) {
                lastError_ = "Could not calculate the next looping BGM PCM chunk.";
                return false;
            }
            if (!SDL_PutAudioStreamData(
                    bgmStream_, bgmPcm_.data() + bgmPcmOffset_,
                    static_cast<int>(amount))) {
                lastError_ = "Could not queue BGM PCM: " +
                    std::string(SDL_GetError());
                return false;
            }
            bgmPcmOffset_ += amount;
            queued += static_cast<int>(amount);
        }
        return true;
#else
        return false;
#endif
    }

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
    float nativeVolume_{resources::kNativeCommonAudioVolumeDefault};
    bool bgmEnabled_{true};
    bool soundEffectsEnabled_{true};
    SDL_AudioStream* bgmStream_{nullptr};
    SDL_AudioSpec bgmFormat_{};
    std::vector<Uint8> bgmPcm_{};
    std::size_t bgmPcmOffset_{0u};
    std::optional<std::int32_t> bgmTrackIndex_{};
    WindowsM4aDecoder m4aDecoder_{};
    std::filesystem::path resourceRoot_{};
    std::array<DecodedSound, resources::kNativeSoundEffectWavFiles.size()>
        decodedSounds_{};
    std::vector<SDL_AudioStream*> activeVoices_{};
    std::string status_{"Native WAV playback is not initialized."};
    std::string lastError_{};
};

} // namespace hills_and_rivers::platform::sdl3
