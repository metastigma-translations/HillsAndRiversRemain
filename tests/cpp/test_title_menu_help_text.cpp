#include "../../platform/sdl3/title_menu_help_text.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

using hills_and_rivers::platform::sdl3::TitleMenuHelpText;
using hills_and_rivers::resources::BinaryPlistStringTableStatus;

namespace {

bool expect(bool value, const char* message) {
    if (!value) std::cerr << "[FAIL] " << message << '\\n';
    return value;
}

std::vector<std::uint8_t> storyHelpBinaryPlist() {
    // bplist00 dictionary {"Story":"Help"}.
    return {
        'b','p','l','i','s','t','0','0',
        0xD1, 0x01, 0x02,
        0x55, 'S','t','o','r','y',
        0x54, 'H','e','l','p',
        0x08, 0x0B, 0x11,
        0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x01,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x03,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x16
    };
}

bool testNativeTitleModeIdsResolveTheOriginalHelpKeys() {
    struct Mapping {
        std::int32_t modeId;
        std::string_view key;
    };
    constexpr std::array<Mapping, 7> mappings{{
        {0, "Story"},
        {1, "Free"},
        {5, "Tutorial"},
        {2, "Epilogue"},
        {4, "Network"},
        {6, "Explain"},
        {7, "Option"}
    }};
    for (const auto& mapping : mappings) {
        if (!expect(
                TitleMenuHelpText::keyForMode(mapping.modeId) == mapping.key,
                "native TitlePicker mode ID maps to the original ExplainMode key")) {
            return false;
        }
    }
    return expect(
        TitleMenuHelpText::keyForMode(3).empty(),
        "Resume is not a TitlePicker mode entry");
}

bool testLocalizedHelpTextLoadsAndFollowsTheSelectedMode() {
    TitleMenuHelpText helpText;
    if (!expect(
            helpText.loadBytes(storyHelpBinaryPlist()) ==
                BinaryPlistStringTableStatus::success,
            "ExplainMode-style binary plist dictionary loads")) {
        return false;
    }
    const auto story = helpText.forMode(0);
    return expect(
            story.has_value() && *story == "Help",
            "selected Story mode resolves the localized help value")
        && expect(
            !helpText.forMode(1).has_value(),
            "a missing mode key does not display another mode's description");
}

} // namespace

int main() {
    const bool passed =
        testNativeTitleModeIdsResolveTheOriginalHelpKeys()
        && testLocalizedHelpTextLoadsAndFollowsTheSelectedMode();
    if (passed) {
        std::cout << "All title menu help text tests passed\\n";
    }
    return passed ? 0 : 1;
}
