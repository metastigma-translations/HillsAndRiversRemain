#include "windows_m4a_decoder.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#endif

namespace hills_and_rivers::platform::sdl3 {

WindowsM4aDecoder::~WindowsM4aDecoder() {
    shutdown();
}

bool WindowsM4aDecoder::initialize(std::string& error) {
#if defined(_WIN32)
    if (mediaFoundationStarted_) return true;

    const HRESULT comResult =
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (SUCCEEDED(comResult)) {
        comInitialized_ = true;
    } else if (comResult != RPC_E_CHANGED_MODE) {
        error = "COM initialization for Media Foundation failed (HRESULT " +
            std::to_string(static_cast<unsigned long>(comResult)) + ").";
        return false;
    }

    const HRESULT startupResult = MFStartup(MF_VERSION, MFSTARTUP_FULL);
    if (FAILED(startupResult)) {
        if (comInitialized_) {
            CoUninitialize();
            comInitialized_ = false;
        }
        error = "Media Foundation startup failed (HRESULT " +
            std::to_string(static_cast<unsigned long>(startupResult)) + ").";
        return false;
    }
    mediaFoundationStarted_ = true;
    return true;
#else
    error = "Native .m4a decoding is currently available only on Windows.";
    return false;
#endif
}

bool WindowsM4aDecoder::decode(
    const std::filesystem::path& looseM4aPath,
    DecodedM4aPcm& output,
    std::string& error) {
#if defined(_WIN32)
    if (!mediaFoundationStarted_) {
        error = "Media Foundation is not initialized.";
        return false;
    }

    Microsoft::WRL::ComPtr<IMFSourceReader> reader;
    const std::wstring widePath = looseM4aPath.wstring();
    HRESULT hr = MFCreateSourceReaderFromURL(
        widePath.c_str(), nullptr, &reader);
    if (FAILED(hr)) {
        error = "Could not open loose M4A file " +
            looseM4aPath.u8string() + " (HRESULT " +
            std::to_string(static_cast<unsigned long>(hr)) + ").";
        return false;
    }

    hr = reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE);
    if (SUCCEEDED(hr)) {
        hr = reader->SetStreamSelection(
            MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
    }

    Microsoft::WRL::ComPtr<IMFMediaType> outputType;
    if (SUCCEEDED(hr)) hr = MFCreateMediaType(&outputType);
    if (SUCCEEDED(hr)) {
        hr = outputType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    }
    if (SUCCEEDED(hr)) {
        hr = outputType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    }
    if (SUCCEEDED(hr)) {
        hr = outputType->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16u);
    }
    if (SUCCEEDED(hr)) {
        hr = reader->SetCurrentMediaType(
            MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, outputType.Get());
    }

    Microsoft::WRL::ComPtr<IMFMediaType> currentType;
    if (SUCCEEDED(hr)) {
        hr = reader->GetCurrentMediaType(
            MF_SOURCE_READER_FIRST_AUDIO_STREAM, &currentType);
    }

    UINT32 sampleRate = 0u;
    UINT32 channels = 0u;
    UINT32 bitsPerSample = 0u;
    if (SUCCEEDED(hr)) {
        hr = currentType->GetUINT32(
            MF_MT_AUDIO_SAMPLES_PER_SECOND, &sampleRate);
    }
    if (SUCCEEDED(hr)) {
        hr = currentType->GetUINT32(
            MF_MT_AUDIO_NUM_CHANNELS, &channels);
    }
    if (SUCCEEDED(hr)) {
        hr = currentType->GetUINT32(
            MF_MT_AUDIO_BITS_PER_SAMPLE, &bitsPerSample);
    }
    if (FAILED(hr) || sampleRate < 8000u || sampleRate > 192000u ||
        channels == 0u || channels > 8u || bitsPerSample != 16u) {
        error = "Media Foundation returned an unsupported PCM format for " +
            looseM4aPath.u8string() + " (HRESULT " +
            std::to_string(static_cast<unsigned long>(hr)) + ").";
        return false;
    }

    DecodedM4aPcm decodedAudio{};
    decodedAudio.format.freq = static_cast<int>(sampleRate);
    decodedAudio.format.channels = static_cast<int>(channels);
    decodedAudio.format.format = SDL_AUDIO_S16LE;

    constexpr std::size_t kMaximumDecodedBgmBytes =
        256u * 1024u * 1024u;
    bool reachedEnd = false;
    while (!reachedEnd) {
        DWORD streamIndex = 0u;
        DWORD flags = 0u;
        LONGLONG timestamp = 0;
        Microsoft::WRL::ComPtr<IMFSample> sample;
        hr = reader->ReadSample(
            MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0u,
            &streamIndex, &flags, &timestamp, &sample);
        if (FAILED(hr)) {
            error = "Media Foundation could not decode " +
                looseM4aPath.u8string() + " (HRESULT " +
                std::to_string(static_cast<unsigned long>(hr)) + ").";
            return false;
        }

        if (sample != nullptr) {
            Microsoft::WRL::ComPtr<IMFMediaBuffer> buffer;
            hr = sample->ConvertToContiguousBuffer(&buffer);
            if (FAILED(hr)) {
                error = "Could not join decoded PCM samples for " +
                    looseM4aPath.u8string() + ".";
                return false;
            }

            BYTE* bytes = nullptr;
            DWORD maximumLength = 0u;
            DWORD currentLength = 0u;
            hr = buffer->Lock(&bytes, &maximumLength, &currentLength);
            if (FAILED(hr)) {
                error = "Could not access decoded PCM samples for " +
                    looseM4aPath.u8string() + ".";
                return false;
            }

            const std::size_t chunkLength =
                static_cast<std::size_t>(currentLength);
            const bool withinLimit =
                chunkLength <= kMaximumDecodedBgmBytes -
                    std::min(decodedAudio.bytes.size(),
                        kMaximumDecodedBgmBytes);
            if (withinLimit) {
                try {
                    decodedAudio.bytes.insert(
                        decodedAudio.bytes.end(), bytes, bytes + currentLength);
                } catch (...) {
                    (void)buffer->Unlock();
                    error = "Not enough memory to cache decoded BGM PCM.";
                    return false;
                }
            }
            (void)buffer->Unlock();

            if (!withinLimit) {
                error = "Decoded BGM exceeds the 256 MiB safety limit: " +
                    looseM4aPath.u8string();
                return false;
            }
        }

        reachedEnd = (flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0u;
    }

    if (decodedAudio.bytes.empty()) {
        error = "Decoded M4A contains no PCM audio: " +
            looseM4aPath.u8string();
        return false;
    }
    const std::size_t frameBytes =
        static_cast<std::size_t>(channels) * sizeof(std::int16_t);
    if (decodedAudio.bytes.size() % frameBytes != 0u) {
        error = "Decoded M4A ends with an incomplete PCM audio frame.";
        return false;
    }

    output = std::move(decodedAudio);
    return true;
#else
    (void)looseM4aPath;
    (void)output;
    error = "Native .m4a decoding is currently available only on Windows.";
    return false;
#endif
}

void WindowsM4aDecoder::shutdown() noexcept {
#if defined(_WIN32)
    if (mediaFoundationStarted_) {
        (void)MFShutdown();
        mediaFoundationStarted_ = false;
    }
    if (comInitialized_) {
        CoUninitialize();
        comInitialized_ = false;
    }
#endif
}

} // namespace hills_and_rivers::platform::sdl3
