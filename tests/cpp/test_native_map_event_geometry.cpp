#include "../../core/game/map_event_geometry.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool near(float actual, float expected, float tolerance = 0.0001F) {
    return std::fabs(actual - expected) <= tolerance;
}

game::MapRouteRuntime makeRuntime() {
    game::MapState map{};
    for (std::size_t index = 0; index < game::kBaseCount; ++index) {
        map.bases[index].baseTypeIndex = 1;
        map.bases[index].ownerStateIndex = 0;
    }
    return game::MapRouteRuntime(map, game::kNativeArmyDataRecordCount);
}

bool testStageMatrixSelectsTheNativeChipDimensions() {
    const auto section0 = game::calculateNativeMapChipDimensions(0);
    const auto section32 = game::calculateNativeMapChipDimensions(32);
    const auto section36 = game::calculateNativeMapChipDimensions(36);
    return expect(section0.has_value()
                      && section0->widthTableIndex == 5
                      && section0->heightTableIndex == 5
                      && section0->width == 41
                      && section0->height == 34,
                  "StageMatrix[0] calculates getChipWidth/getChipHeight from stage-size tables")
        && expect(section32.has_value()
                      && section32->widthTableIndex == 7
                      && section32->heightTableIndex == 7
                      && section32->width == 37
                      && section32->height == 31,
                  "StageMatrix[32] uses its width/height selector pair")
        && expect(section36.has_value()
                      && section36->widthTableIndex == 5
                      && section36->heightTableIndex == 10
                      && section36->width == 41
                      && section36->height == 33,
                  "mixed width/height StageMatrix selectors are applied independently");
}

bool testInvalidStageSelectorDoesNotInventChipSize() {
    const auto negative = game::calculateNativeMapChipDimensions(-1);
    const auto outOfRange = game::calculateNativeMapChipDimensions(40);
    return expect(!negative.has_value() && !outOfRange.has_value(),
                  "map/stage selectors outside StageMatrix[0..39] remain unavailable");
}

bool testGetEventPosInterpolatesTheNativeBaseGrid() {
    auto runtime = makeRuntime();
    const auto point = game::calculateNativeMapEventPosition(runtime, 2, 0);
    return expect(near(point.x, 346.666656F)
                      && near(point.y, 160.0F),
                  "getEventPos uses BASE_DATA (1,1)-(0,0) spacing divided by three");
}

bool testGetEventPosUsesSignedTruncationForNegativeCoordinates() {
    auto runtime = makeRuntime();
    const auto negative = game::calculateNativeMapEventPosition(runtime, -1, 0);
    const auto positive = game::calculateNativeMapEventPosition(runtime, 2, 0);
    return expect(near(negative.x, 186.666672F)
                      && near(negative.y, 160.0F),
                  "negative coordinate division and remainder follow ARM truncation toward zero")
        && expect(near(positive.x, 346.666656F),
                  "positive coordinate interpolation remains consistent");
}

bool testGetBasePosReturnsZeroForAnOutOfGridCell() {
    auto runtime = makeRuntime();
    const auto event = game::calculateNativeMapEventPosition(runtime, 30, 0);
    return expect(near(event.x, 0.0F) && near(event.y, 160.0F),
                  "getBasePos retains its zero-vector fallback when no grid cell matches");
}

} // namespace

int main() {
    const bool passed =
        testStageMatrixSelectsTheNativeChipDimensions()
        && testInvalidStageSelectorDoesNotInventChipSize()
        && testGetEventPosInterpolatesTheNativeBaseGrid()
        && testGetEventPosUsesSignedTruncationForNegativeCoordinates()
        && testGetBasePosReturnsZeroForAnOutOfGridCell();
    if (passed) {
        std::cout << "All native map event geometry tests passed\n";
    }
    return passed ? 0 : 1;
}
