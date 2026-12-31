#include "../../core/resources/native_background_music_catalog.hpp"
#include "../../core/resources/native_sound_effect_catalog.hpp"
#include "../../platform/sdl3/windows_m4a_decoder.hpp"

#include <SDL3/SDL.h>

#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: test_native_audio_assets <loose-game-resource-root>\\n";
        return 2;
    }

    const std::filesystem::path root = std::filesystem::path(argv[1]);
    using namespace hills_and_rivers::resources;
    using hills_and_rivers::platform::sdl3::DecodedM4aPcm;
    using hills_and_rivers::platform::sdl3::WindowsM4aDecoder;

    for (const std::string_view filename : kNativeSoundEffectWavFiles) {
        const std::filesystem::path path = root / std::string(filename);
        const std::string utf8Path = path.string();
        SDL_AudioSpec spec{};
        Uint8* pcm = nullptr;
        Uint32 pcmLength = 0u;
        if (!SDL_LoadWAV(utf8Path.c_str(), &spec, &pcm, &pcmLength)) {
            std::cerr << "SDL_LoadWAV failed for " << utf8Path << ": "
                      << SDL_GetError() << '\\n';
            return 1;
        }
        const bool valid = pcm != nullptr && pcmLength > 0u &&
            spec.freq > 0 && spec.channels > 0;
        SDL_free(pcm);
        if (!valid) {
            std::cerr << "WAV contains no playable sample data: "
                      << utf8Path << '\\n';
            return 1;
        }
    }

    WindowsM4aDecoder decoder;
    std::string error;
    if (!decoder.initialize(error)) {
        std::cerr << "Media Foundation initialization failed: "
                  << error << '\\n';
        return 1;
    }

    for (std::size_t track = 0;
         track < kNativeBackgroundMusicBasenames.size(); ++track) {
        const std::string filename =
            std::string(kNativeBackgroundMusicBasenames[track]) + ".m4a";
        DecodedM4aPcm decoded{};
        if (!decoder.decode(root / filename, decoded, error)) {
            std::cerr << "M4A decode failed for " << filename
                      << ": " << error << '\\n';
            decoder.shutdown();
            return 1;
        }
        if (decoded.bytes.empty() || decoded.format.freq <= 0 ||
            decoded.format.channels <= 0) {
            std::cerr << "M4A decoder returned empty PCM for "
                      << filename << '\\n';
            decoder.shutdown();
            return 1;
        }
        std::cout << filename << ": "
                  << decoded.format.freq << " Hz, "
                  << decoded.format.channels << " channels, "
                  << decoded.bytes.size() << " decoded bytes\\n";
    }

    decoder.shutdown();
    std::cout << "All 30 native WAV effects and 10 M4A tracks loaded/decoded.\\n";
    return 0;
}
