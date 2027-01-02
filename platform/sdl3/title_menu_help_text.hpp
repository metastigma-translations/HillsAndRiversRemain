#pragma once

#include "../../core/resources/binary_plist_string_table.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

namespace hills_and_rivers::platform::sdl3 {

class TitleMenuHelpText final {
public:
    [[nodiscard]] hills_and_rivers::resources::BinaryPlistStringTableStatus
    loadFile(const std::filesystem::path& path) {
        return table_.loadFile(path);
    }

    [[nodiscard]] hills_and_rivers::resources::BinaryPlistStringTableStatus
    loadBytes(const std::vector<std::uint8_t>& bytes) {
        return table_.loadBytes(bytes);
    }

    [[nodiscard]] std::optional<std::string_view> forMode(
        std::int32_t modeId) const noexcept {
        const std::string_view key = keyForMode(modeId);
        if (key.empty()) return std::nullopt;
        return table_.find(key);
    }

    [[nodiscard]] static constexpr std::string_view keyForMode(
        std::int32_t modeId) noexcept {
        switch (modeId) {
        case 0: return "Story";
        case 1: return "Free";
        case 5: return "Tutorial";
        case 2: return "Epilogue";
        case 4: return "Network";
        case 6: return "Explain";
        case 7: return "Option";
        default: return {};
        }
    }

private:
    hills_and_rivers::resources::BinaryPlistStringTable table_{};
};

} // namespace hills_and_rivers::platform::sdl3
