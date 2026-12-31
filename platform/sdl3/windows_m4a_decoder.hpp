#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>
#include <vector>

namespace hills_and_rivers::platform::sdl3 {

struct DecodedM4aPcm {
    SDL_AudioSpec format{};
    std::vector<Uint8> bytes{};
};

// Windows Media Foundation adapter. The decoder reads only the supplied
// loose .m4a file path and returns interleaved 16-bit PCM for SDL3.
class WindowsM4aDecoder final {
public:
    WindowsM4aDecoder() = default;
    WindowsM4aDecoder(const WindowsM4aDecoder&) = delete;
    WindowsM4aDecoder& operator=(const WindowsM4aDecoder&) = delete;
    ~WindowsM4aDecoder();

    [[nodiscard]] bool initialize(std::string& error);
    [[nodiscard]] bool decode(
        const std::filesystem::path& looseM4aPath,
        DecodedM4aPcm& output,
        std::string& error);
    void shutdown() noexcept;

private:
    bool comInitialized_{false};
    bool mediaFoundationStarted_{false};
};

} // namespace hills_and_rivers::platform::sdl3
