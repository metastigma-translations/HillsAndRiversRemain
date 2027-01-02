#include "../../platform/sdl3/title_menu_help_text.hpp"
#include "../../platform/sdl3/title_menu_layout.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

using hills_and_rivers::platform::sdl3::TitleMenuHelpText;
using hills_and_rivers::platform::sdl3::TitleModeFlags;
using hills_and_rivers::platform::sdl3::buildTitleMenuModeList;
using hills_and_rivers::platform::sdl3::titleMenuSequence;
using hills_and_rivers::platform::sdl3::titleMenuRowGeometry;
using hills_and_rivers::platform::sdl3::titleCopyrightGeometry;
using hills_and_rivers::platform::sdl3::titleBootLogoGeometry;
using hills_and_rivers::platform::sdl3::TitleMenuScrollState;
using hills_and_rivers::platform::sdl3::titleMenuAnimatedRows;
using hills_and_rivers::resources::BinaryPlistStringTableStatus;

namespace {

bool expect(bool value, const char* message) {
    if (!value) std::cerr << "[FAIL] " << message << '\n';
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

bool testNativeModeListUsesSaveDataOrderAndUnconditionalTutorial() {
    const auto ids = buildTitleMenuModeList(TitleModeFlags{});
    constexpr std::array<std::int32_t, 5> expected{{0, 1, 5, 6, 7}};
    if (!expect(ids.size() == expected.size(),
                "Windows title defaults expose Story, Free, Tutorial, Description and Options")) {
        return false;
    }
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (!expect(ids[i] == expected[i],
                    "native TitlePicker mode order is preserved")) {
            return false;
        }
    }

    TitleModeFlags noModes{};
    noModes.story = false;
    noModes.free = false;
    noModes.description = false;
    noModes.options = false;
    const auto tutorialOnly = buildTitleMenuModeList(noModes);
    return expect(
        tutorialOnly.size() == 1u && tutorialOnly.front() == 5,
        "Tutorial remains present when all SaveData::Mode flags are off");
}

bool testFiveRowSequenceAndNativeGeometry() {
    const auto ids = buildTitleMenuModeList(TitleModeFlags{});
    const auto sequence = titleMenuSequence(ids, 0u);
    constexpr std::array<std::int32_t, 5> expected{{6, 7, 0, 1, 5}};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (!expect(sequence[i] == expected[i],
                    "five menu rows wrap around selected TitlePicker item")) {
            return false;
        }
    }

    constexpr std::array<float, 5> ys{{
        117.0F, 141.0F, 165.0F, 205.0F, 245.0F
    }};
    constexpr std::array<float, 5> scales{{
        0.6F, 0.8F, 1.0F, 0.8F, 0.6F
    }};
    for (std::size_t i = 0; i < ys.size(); ++i) {
        const auto row = titleMenuRowGeometry(i);
        if (!expect(row.x == 226.0F && row.y == ys[i],
                    "title rows use the right-side native menu coordinates")
            || !expect(row.scale == scales[i],
                       "title row uses native far/near/selected scale")
            || !expect(row.width == 225.0F * scales[i] &&
                       row.height == 40.0F * scales[i],
                       "title row keeps original 225x40 atlas crop geometry")) {
            return false;
        }
    }
    return true;
}


bool testIosOptionsSelectionShowsDescriptionAndStoryNeighbors() {
    const auto ids = buildTitleMenuModeList(TitleModeFlags{});
    const auto sequence = titleMenuSequence(ids, ids.size() - 1u);
    constexpr std::array<std::int32_t, 5> expected{{
        5, 6, 7, 0, 1
    }};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (!expect(sequence[i] == expected[i],
                    "Options selection has the same surrounding modes as the iOS title screenshot")) {
            return false;
        }
    }
    const auto descriptionRow = titleMenuRowGeometry(1u);
    const auto optionsRow = titleMenuRowGeometry(2u);
    const auto storyRow = titleMenuRowGeometry(3u);
    return expect(descriptionRow.y == 141.0F &&
                  optionsRow.y == 165.0F && storyRow.y == 205.0F,
                  "Description, Options and Story occupy the three visible rows");
}

bool testTitleMenuWheelAndSwipeDriveTheSameScrollState() {
    TitleMenuScrollState wheel{};
    wheel.reset(0);
    wheel.scrollBy(1.0F);
    if (!expect(wheel.selectedIndex(4u) == 1u,
                "one downward wheel step selects the next menu entry")) {
        return false;
    }
    wheel.update(0.04F);
    if (!expect(wheel.position > 0.0F && wheel.position < 1.0F,
                "wheel navigation animates instead of snapping the textures")) {
        return false;
    }
    for (int tick = 0; tick < 8; ++tick) wheel.update(0.1F);
    if (!expect(wheel.position == 1.0F,
                "scroll easing settles on the selected native item")) {
        return false;
    }

    TitleMenuScrollState swipe{};
    swipe.reset(0);
    swipe.beginPointer(200.0F);
    swipe.movePointer(168.0F);
    if (!expect(swipe.selectedIndex(4u) == 1u,
                "an upward 32-pixel finger drag advances one menu item")) {
        return false;
    }
    if (!expect(swipe.endPointer(),
                "a swipe is distinguished from a tap and cannot activate a row")) {
        return false;
    }
    swipe.update(0.1F);
    if (!expect(swipe.position == 1.0F,
                "released swipe snaps to the nearest menu entry")) {
        return false;
    }

    TitleMenuScrollState tap{};
    tap.reset(2);
    tap.beginPointer(165.0F);
    tap.movePointer(162.0F);
    return expect(!tap.endPointer(),
                  "a short finger movement remains a tap, not a scroll")
        && expect(tap.selectedIndex(4u) == 2u,
                  "a tap leaves the currently centered menu item selected");
}

bool testTitleMenuTextureRowsInterpolateAcrossNativeSlots() {
    const auto ids = buildTitleMenuModeList(TitleModeFlags{});
    const auto initial = titleMenuAnimatedRows(ids, 0.0F);
    const auto halfway = titleMenuAnimatedRows(ids, 0.5F);
    const auto next = titleMenuAnimatedRows(ids, 1.0F);

    return expect(initial[1].modeId == 7 &&
                  initial[1].y == 141.0F &&
                  initial[1].scale == 0.8F,
                  "unscrolled texture rows begin at their original native positions")
        && expect(halfway[2].modeId == 0 && halfway[2].y == 153.0F &&
                  halfway[2].scale == 0.9F,
                  "the focused texture slides between native rows during scrolling")
        && expect(halfway[3].modeId == 1 && halfway[3].y == 185.0F &&
                  halfway[3].scale == 0.9F,
                  "the next texture grows toward the central selection slot")
        && expect(next[1].modeId == 0 && next[1].y == 141.0F &&
                  next[1].scale == 0.8F,
                  "the previous selected texture settles in the upper native row")
        && expect(next[2].modeId == 1 && next[2].y == 165.0F &&
                  next[2].scale == 1.0F,
                  "the next texture lands on the central focus row after one step")
        && expect(next[3].modeId == 5 && next[3].y == 205.0F &&
                  next[3].scale == 0.8F,
                  "the following texture settles in the lower native row")
        && expect(initial[5].y > 269.0F && halfway[5].y < initial[5].y &&
                  next[4].modeId == 7 && next[4].y == 245.0F &&
                  next[5].y > 269.0F,
                  "the entering texture hands off to the fifth row at the scroll boundary");
}

bool testBootLogoIsCenteredInTheTitleCanvas() {
    const auto logo = titleBootLogoGeometry(400.0F, 200.0F);
    const auto nativeLogo = titleBootLogoGeometry(512.0F, 64.0F);
    return expect(logo.width == 340.0F && logo.height == 170.0F,
                  "Boot logo keeps the existing maximum fit bounds")
        && expect(logo.x == 70.0F && logo.y == 75.0F,
                  "Boot logo is centered in the complete 480x320 title canvas")
        && expect(logo.x + logo.width * 0.5F == 240.0F &&
                  logo.y + logo.height * 0.5F == 160.0F,
                  "Boot logo center equals the logical screen center")
        && expect(nativeLogo.width == 340.0F && nativeLogo.height == 42.5F &&
                  nativeLogo.x == 70.0F && nativeLogo.y == 138.75F,
                  "the actual 512x64 Square Enix PNG is fitted and centered")
        && expect(nativeLogo.x + nativeLogo.width * 0.5F == 240.0F &&
                  nativeLogo.y + nativeLogo.height * 0.5F == 160.0F,
                  "the actual Square Enix image center equals the 480x320 canvas center")
        && expect(titleBootLogoGeometry(0.0F, 100.0F).width == 0.0F,
                  "invalid logo dimensions yield an empty render rectangle");
}

bool testCopyrightUsesNativeTitleScenePosition() {
    const auto rect = titleCopyrightGeometry(480.0F, 18.0F);
    return expect(rect.x == 0.0F && rect.y == 302.875F,
                  "copyright uses native Title::drawCopyright coordinates")
        && expect(rect.width == 480.0F && rect.height == 18.0F,
                  "copyright keeps the texture's native dimensions");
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
        && testNativeModeListUsesSaveDataOrderAndUnconditionalTutorial()
        && testFiveRowSequenceAndNativeGeometry()
        && testIosOptionsSelectionShowsDescriptionAndStoryNeighbors()
        && testTitleMenuWheelAndSwipeDriveTheSameScrollState()
        && testTitleMenuTextureRowsInterpolateAcrossNativeSlots()
        && testBootLogoIsCenteredInTheTitleCanvas()
        && testCopyrightUsesNativeTitleScenePosition()
        && testLocalizedHelpTextLoadsAndFollowsTheSelectedMode();
    if (passed) {
        std::cout << "All title menu help text tests passed\n";
    }
    return passed ? 0 : 1;
}
