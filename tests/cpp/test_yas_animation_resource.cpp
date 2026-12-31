#include "../../core/resources/yas_animation_resource.hpp"
#include "../../core/resources/yas_frame_draw_plan.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace hills_and_rivers::resources;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

void appendU16(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value & 0xFFu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xFFu));
}

void appendU32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value & 0xFFu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xFFu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xFFu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xFFu));
}

void writeU32(std::vector<std::uint8_t>& bytes,
              std::size_t offset,
              std::uint32_t value) {
    for (std::size_t i = 0; i < 4u; ++i) {
        bytes[offset + i] = static_cast<std::uint8_t>(
            (value >> (8u * i)) & 0xFFu);
    }
}

std::vector<std::uint8_t> makeValidYas() {
    std::vector<std::uint8_t> bytes{
        'Y', 'A', 'S', 0
    };
    appendU32(bytes, 1u);   // version
    appendU32(bytes, 0u);   // unknown header word
    appendU32(bytes, 2u);   // frame count
    appendU32(bytes, 32u);  // sections offset
    appendU32(bytes, 64u);  // two name slots
    appendU32(bytes, 32u);  // one texture record
    appendU32(bytes, 28u);  // frame data: 12 + 16 bytes

    // Name slot zero is intentionally empty and retained.
    bytes.insert(bytes.end(), 32u, 0u);
    const std::string name = "teleporter.png";
    bytes.insert(bytes.end(), name.begin(), name.end());
    bytes.insert(bytes.end(), 32u - name.size(), 0u);

    appendU32(bytes, 1u);       // name slot
    appendU16(bytes, 2u);       // draw x
    appendU16(bytes, 0xFFFDu);  // draw y = -3
    appendU16(bytes, 7u);       // unknown +0x08
    appendU16(bytes, 0u);       // unknown +0x0A
    appendU16(bytes, 16u);      // draw width
    appendU16(bytes, 20u);      // draw height
    appendU16(bytes, 1u);       // source x
    appendU16(bytes, 2u);       // source y
    appendU16(bytes, 0xFFFBu);  // source width = -5 / horizontal flip
    appendU16(bytes, 6u);       // source height
    appendU16(bytes, 0u);       // unknown +0x18
    appendU16(bytes, 0u);       // unknown +0x1A
    bytes.insert(bytes.end(), {0xF8u, 0xF8u, 0xF8u, 0xA5u});

    // Frame 0: duration 1, one texture-record reference.
    bytes.insert(bytes.end(), {1u, 0x11u, 0x12u, 0x13u,
                               1u, 0x21u, 0x22u, 0x23u});
    appendU32(bytes, 0u);

    // Frame 1: duration 3, two references to the same texture record.
    bytes.insert(bytes.end(), {3u, 0x31u, 0x32u, 0x33u,
                               2u, 0x41u, 0x42u, 0x43u});
    appendU32(bytes, 0u);
    appendU32(bytes, 0u);
    return bytes;
}

bool testValidResourcePreservesNativeTextureAndFrameFields() {
    const auto parsed = parseYasAnimation(makeValidYas());
    if (!expect(static_cast<bool>(parsed),
                "a valid two-frame YAS resource parses")) {
        return false;
    }

    const auto& resource = *parsed.resource;
    const auto& texture = resource.textureRecords[0];
    const auto& first = resource.frames[0];
    const auto& second = resource.frames[1];
    return expect(resource.versionField == 1u
                  && resource.unknownHeaderWord == 0u
                  && resource.sectionsOffset == 32u
                  && resource.fileSize == 156u,
                  "header fields and exact file size are retained")
        && expect(resource.textureNames.size() == 2u
                  && resource.textureNames[0].empty()
                  && resource.textureNames[1] == "teleporter.png",
                  "the reserved empty slot zero and named slot one are retained")
        && expect(texture.nameSlot == 1u
                  && texture.drawX == 2
                  && texture.drawY == -3
                  && texture.drawWidth == 16
                  && texture.drawHeight == 20
                  && texture.sourceX == 1
                  && texture.sourceY == 2
                  && texture.sourceWidthSigned == -5
                  && texture.sourceHeightSigned == 6
                  && texture.modulation == 0xA5u,
                  "signed destination/source values and RGBA modulation are decoded")
        && expect(texture.unknown08 == 7u
                  && texture.opaqueBytes1C1E ==
                      std::array<std::uint8_t, 3>{{0xF8u, 0xF8u, 0xF8u}},
                  "unknown texture fields remain available without interpretation")
        && expect(resource.frames.size() == 2u
                  && first.durationTicks == 1
                  && first.textureRecordIndices ==
                      std::vector<std::uint32_t>{0u}
                  && second.durationTicks == 3
                  && second.textureRecordIndices ==
                      std::vector<std::uint32_t>{0u, 0u},
                  "variable-length frames retain signed durations and texture indices")
        && expect(first.unknownHeaderBytes ==
                      std::array<std::uint8_t, 3>{{0x11u, 0x12u, 0x13u}}
                  && second.unknownPaddingBytes ==
                      std::array<std::uint8_t, 3>{{0x41u, 0x42u, 0x43u}},
                  "opaque frame bytes are preserved");
}

bool testRejectsMalformedSectionAndReferenceBounds() {
    auto badSignature = makeValidYas();
    badSignature[0] = 'X';
    const auto signatureResult = parseYasAnimation(badSignature);

    auto badNameTable = makeValidYas();
    writeU32(badNameTable, 0x14u, 63u);
    const auto nameSizeResult = parseYasAnimation(badNameTable);

    auto badTextureIndex = makeValidYas();
    // First frame's reference begins after header + name slots + texture record.
    writeU32(badTextureIndex, 32u + 64u + 32u + 8u, 1u);
    const auto textureIndexResult = parseYasAnimation(badTextureIndex);

    auto badNameTerminator = makeValidYas();
    for (std::size_t i = 32u + 32u; i < 32u + 64u; ++i) {
        badNameTerminator[i] = 'A';
    }
    const auto terminatorResult = parseYasAnimation(badNameTerminator);

    return expect(signatureResult.error == YasParseError::invalid_signature,
                  "invalid YAS signature is rejected")
        && expect(nameSizeResult.error == YasParseError::invalid_name_table_size,
                  "non-32-byte-aligned name table size is rejected")
        && expect(textureIndexResult.error ==
                      YasParseError::invalid_texture_record_reference,
                  "frame references outside the texture table are rejected")
        && expect(terminatorResult.error ==
                      YasParseError::unterminated_name_slot,
                  "unterminated fixed-width texture names are rejected");
}

bool testYasAnimationCursorMatchesNativePlaybackModes() {
    const auto parsed = parseYasAnimation(makeValidYas());
    if (!expect(static_cast<bool>(parsed),
                "cursor fixture parses before playback")) {
        return false;
    }

    YasAnimationCursor hideOnce{};
    if (!expect(hideOnce.start(
                    *parsed.resource, YasPlaybackMode::play_once_and_hide),
                "mode 1 starts on a nonempty resource")) {
        return false;
    }
    const auto firstTick = hideOnce.updateOneNativeTick();
    const auto hideSecondTick = hideOnce.updateOneNativeTick();
    const auto hideThirdTick = hideOnce.updateOneNativeTick();
    const auto hideFourthTick = hideOnce.updateOneNativeTick();

    YasAnimationCursor holdLast{};
    const bool holdStarted = holdLast.start(
        *parsed.resource, YasPlaybackMode::hold_last_frame);
    const auto holdFirstTick = holdLast.updateOneNativeTick();
    (void)holdLast.updateOneNativeTick();
    (void)holdLast.updateOneNativeTick();
    const auto holdFourthTick = holdLast.updateOneNativeTick();

    YasAnimationCursor loop{};
    const bool loopStarted = loop.start(*parsed.resource, YasPlaybackMode::loop);
    const auto loopFirstTick = loop.updateOneNativeTick();
    const auto loopSecondTick = loop.updateOneNativeTick();
    const auto loopThirdTick = loop.updateOneNativeTick();
    const auto loopFourthTick = loop.updateOneNativeTick();

    YasAnimationCursor paused{};
    const bool pauseStarted = paused.start(
        *parsed.resource, YasPlaybackMode::loop);
    paused.setVisible(false);
    const auto hiddenTick = paused.updateOneNativeTick();
    const bool hiddenStatePreserved =
        paused.frameIndex() == 0u && paused.elapsedTicksInFrame() == 0;
    paused.setVisible(true);
    const auto resumedTick = paused.updateOneNativeTick();
    paused.stop();

    return expect(firstTick == YasPlaybackUpdate::advanced_frame
                  && hideSecondTick == YasPlaybackUpdate::same_frame
                  && hideThirdTick == YasPlaybackUpdate::same_frame
                  && hideFourthTick == YasPlaybackUpdate::completed
                  && hideOnce.playbackState() == 5
                  && hideOnce.isPlayEnd() && hideOnce.isPlaying()
                  && !hideOnce.visible() && hideOnce.frameIndex() == 0u,
                  "native mode 1 hides, resets the frame index and enters terminal state")
        && expect(holdStarted
                  && holdFirstTick == YasPlaybackUpdate::advanced_frame
                  && holdFourthTick == YasPlaybackUpdate::completed
                  && holdLast.playbackState() == 5
                  && holdLast.isPlayEnd() && holdLast.visible()
                  && holdLast.frameIndex() == 1u,
                  "native mode 0 remains visible on the final frame")
        && expect(loopStarted
                  && loopFirstTick == YasPlaybackUpdate::advanced_frame
                  && loopSecondTick == YasPlaybackUpdate::same_frame
                  && loopThirdTick == YasPlaybackUpdate::same_frame
                  && loopFourthTick == YasPlaybackUpdate::advanced_frame
                  && loop.frameIndex() == 0u && loop.playbackState() == 3
                  && loop.isPlaying() && loop.visible() && !loop.isPlayEnd(),
                  "native mode 2 loops at frame zero without terminal state")
        && expect(pauseStarted
                  && hiddenTick == YasPlaybackUpdate::paused
                  && hiddenStatePreserved
                  && resumedTick == YasPlaybackUpdate::advanced_frame
                  && !paused.isPlayEnd(),
                  "hidden animation updates are gated and resume without losing the frame")
        && expect(!paused.isPlaying() && !paused.isPlayEnd()
                  && paused.playbackState() == 3
                  && paused.currentFrame() != nullptr
                  && paused.frameIndex() == 1u,
                  "native stop clears only the playing flag and retains animation state");
}

bool testDiskLoaderChecksOpenSizeAndParsesResource() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        "hrr_yas_animation_resource_test.yas";
    std::error_code removeError;
    std::filesystem::remove(path, removeError);

    const auto missing = loadYasAnimationFile(path);

    const auto bytes = makeValidYas();
    {
        std::ofstream output(path, std::ios::binary);
        if (!output.is_open()) {
            return expect(false, "temporary YAS file can be created");
        }
        output.write(
            reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        if (!output) {
            std::filesystem::remove(path, removeError);
            return expect(false, "temporary YAS fixture is written completely");
        }
    }

    const auto loaded = loadYasAnimationFile(path);
    const auto tooLarge = loadYasAnimationFile(path, 64u);
    std::filesystem::remove(path, removeError);

    return expect(missing.error == YasParseError::file_size_unavailable,
                  "missing YAS path fails before opening")
        && expect(static_cast<bool>(loaded)
                  && loaded.resource->frames.size() == 2u,
                  "disk-backed loader parses a complete YAS file")
        && expect(tooLarge.error == YasParseError::file_too_large,
                  "disk-backed loader enforces its file size limit");
}

bool testRejectsTruncationAndUnconsumedFrameBytes() {
    auto truncatedHeader = makeValidYas();
    truncatedHeader.resize(17u);
    const auto headerResult = parseYasAnimation(truncatedHeader);

    auto truncatedFrame = makeValidYas();
    truncatedFrame.pop_back();
    const auto frameResult = parseYasAnimation(truncatedFrame);

    auto extraFrameByte = makeValidYas();
    extraFrameByte.push_back(0xEEu);
    const auto trailingResult = parseYasAnimation(extraFrameByte);

    return expect(headerResult.error == YasParseError::truncated_header,
                  "truncated 32-byte header is rejected")
        && expect(frameResult.error == YasParseError::section_bounds_mismatch,
                  "frame section length inconsistent with file size is rejected")
        && expect(trailingResult.error == YasParseError::section_bounds_mismatch,
                  "unaccounted trailing bytes are rejected");
}


bool testYasFrameDrawPlanExpandsFrameRecordsAcrossAnimationOrigins() {
    const auto parsed = parseYasAnimation(makeValidYas());
    if (!expect(static_cast<bool>(parsed),
                "YAS draw-plan fixture parses")) {
        return false;
    }

    const std::vector<YasAnimationDrawOrigin> origins{
        {100.0F, 200.0F}, {300.0F, 400.0F}
    };
    const auto plan = buildYasFrameDrawPlan(*parsed.resource, 1u, origins);
    if (!expect(static_cast<bool>(plan) && plan.commands.size() == 4u,
                "every frame texture reference expands across each native animation origin")) {
        return false;
    }

    const auto& first = plan.commands[0];
    const auto& second = plan.commands[1];
    const auto& third = plan.commands[2];
    return expect(first.textureRecordIndex == 0u
                  && first.textureName == "teleporter.png"
                  && first.destinationX == 102.0F
                  && first.destinationY == 197.0F
                  && first.destinationWidth == 16
                  && first.destinationHeight == 20,
                  "first command preserves the record's destination rectangle and texture name")
        && expect(second.destinationX == 302.0F
                  && second.destinationY == 397.0F
                  && third.destinationX == first.destinationX
                  && third.destinationY == first.destinationY,
                  "record order and per-origin order are retained without merging duplicate references")
        && expect(first.sourceX == 1 && first.sourceY == 2
                  && first.sourceWidth == 5 && first.sourceHeight == 6
                  && first.flipHorizontal && !first.flipVertical
                  && first.modulation == 0xA5u,
                  "source crop, signed horizontal flip and RGBA modulation are preserved");
}

bool testYasFrameDrawPlanRejectsInvalidReferencesAndKeepsFlipFallback() {
    const auto parsed = parseYasAnimation(makeValidYas());
    if (!expect(static_cast<bool>(parsed),
                "YAS error-path fixture parses")) {
        return false;
    }
    const std::vector<YasAnimationDrawOrigin> origin{{10.0F, 20.0F}};

    const auto badFrame = buildYasFrameDrawPlan(*parsed.resource, 2u, origin);
    auto badRecordResource = *parsed.resource;
    badRecordResource.frames[1].textureRecordIndices[0] = 9u;
    const auto badRecord =
        buildYasFrameDrawPlan(badRecordResource, 1u, origin);
    auto badNameResource = *parsed.resource;
    badNameResource.textureRecords[0].nameSlot = 9u;
    const auto badName = buildYasFrameDrawPlan(badNameResource, 0u, origin);

    auto flippedResource = *parsed.resource;
    flippedResource.textureRecords[0].sourceWidthSigned = 5;
    flippedResource.textureRecords[0].sourceHeightSigned = -6;
    const auto flipped = buildYasFrameDrawPlan(
        flippedResource, 0u, origin, true);

    return expect(badFrame.error ==
                      YasFrameDrawPlanError::frame_index_out_of_range,
                  "a frame outside the resource is rejected")
        && expect(badRecord.error ==
                      YasFrameDrawPlanError::texture_record_index_out_of_range
                  && badRecord.commands.empty(),
                  "an invalid frame texture reference fails without a partial draw plan")
        && expect(badName.error ==
                      YasFrameDrawPlanError::texture_name_slot_out_of_range
                  && badName.commands.empty(),
                  "an invalid texture-name slot fails without a partial draw plan")
        && expect(static_cast<bool>(flipped) && flipped.commands.size() == 1u
                  && flipped.commands[0].flipHorizontal
                  && flipped.commands[0].flipVertical,
                  "nonnegative source width uses the native animation flip fallback and height flips independently");
}

} // namespace

int main() {
    const bool passed =
        testValidResourcePreservesNativeTextureAndFrameFields()
        && testRejectsMalformedSectionAndReferenceBounds()
        && testYasAnimationCursorMatchesNativePlaybackModes()
        && testDiskLoaderChecksOpenSizeAndParsesResource()
        && testRejectsTruncationAndUnconsumedFrameBytes()
        && testYasFrameDrawPlanExpandsFrameRecordsAcrossAnimationOrigins()
        && testYasFrameDrawPlanRejectsInvalidReferencesAndKeepsFlipFallback();

    if (!passed) return 1;
    std::cout << "[PASS] 7 native YAS resource test groups\n";
}
