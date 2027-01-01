#include "../../core/game/map_route_runtime.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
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

game::ArmyRouteState makeArmy(
    std::int32_t direction,
    std::int32_t chain,
    std::int32_t progress,
    std::int32_t limit = 30,
    std::int32_t span = 10)
{
    game::ArmyRouteState army{};
    army.ownerStateIndex = 0;
    army.sourceBaseIndex = 0;
    army.direction = direction;
    army.nextBaseIndex = 1;
    army.chainIndex = chain;
    army.movementProgress.restoreRawValues(progress, limit, span);
    return army;
}

const game::ArmyPathBasePoint sourcePoint{240.0F, 160.0F};
const game::ArmyPathBasePoint targetPoint{400.0F, 160.0F};

bool testGetArmyPathSourceSegmentEndpoints() {
    const auto army = makeArmy(0, 1, 0);
    const auto path =
        game::calculateNativeArmyPath(army, sourcePoint, targetPoint);
    return expect(static_cast<bool>(path),
                  "GetArmyPath resolves an active source-exit segment")
        && expect(path.path.segment == game::NativeArmyPathSegment::source_exit,
                  "progress below +0x24 selects the source-exit segment")
        && expect(near(path.path.startX, 272.0F)
                      && near(path.path.startY, 192.0F),
                  "the source segment begins at the base center (+32,+32)")
        && expect(near(path.path.endX, 272.0F)
                      && near(path.path.endY, 151.0F),
                  "direction selector zero supplies the source exit offset");
}

bool testGetArmyPointInterpolatesSourceSegment() {
    const auto army = makeArmy(0, 1, 5);
    const auto point =
        game::calculateNativeArmyPoint(army, sourcePoint, targetPoint);
    return expect(static_cast<bool>(point),
                  "GetArmyPoint succeeds inside the source segment")
        && expect(point.segment == game::NativeArmyPathSegment::source_exit,
                  "source-segment point keeps the first trajectory segment")
        && expect(near(point.progressFraction, 0.5F),
                  "source fraction is progress divided by +0x24")
        && expect(near(point.point.x, 272.0F)
                      && near(point.point.y, 171.5F),
                  "the source segment point is linearly interpolated in map space");
}

bool testEqualityAtSegmentSpanSelectsMiddleSegment() {
    const auto army = makeArmy(0, 1, 10);
    const auto path =
        game::calculateNativeArmyPath(army, sourcePoint, targetPoint);
    const auto point =
        game::calculateNativeArmyPoint(army, sourcePoint, targetPoint);
    return expect(static_cast<bool>(path) && static_cast<bool>(point),
                  "GetArmyPath/GetArmyPoint succeed at the first boundary")
        && expect(path.path.segment == game::NativeArmyPathSegment::road_middle
                      && point.segment == game::NativeArmyPathSegment::road_middle,
                  "progress == +0x24 belongs to the middle route segment")
        && expect(near(point.progressFraction, 0.0F)
                      && near(point.point.x, path.path.startX)
                      && near(point.point.y, path.path.startY),
                  "middle segment begins at the same source exit point");
}

bool testGetArmyPointInterpolatesMiddleRoadSegment() {
    const auto army = makeArmy(0, 1, 15);
    const auto path =
        game::calculateNativeArmyPath(army, sourcePoint, targetPoint);
    const auto point =
        game::calculateNativeArmyPoint(army, sourcePoint, targetPoint);
    return expect(static_cast<bool>(path) && static_cast<bool>(point),
                  "middle-road geometry is available")
        && expect(path.path.segment == game::NativeArmyPathSegment::road_middle,
                  "progress between +0x24 and +0x20-+0x24 selects road segment")
        && expect(near(point.progressFraction, 0.5F),
                  "middle fraction divides by +0x20 - 2*+0x24")
        && expect(near(point.point.x, 352.0F)
                      && near(point.point.y, 191.5F),
                  "middle-road point interpolates between source exit and target entry");
}

bool testEqualityAtTargetBoundarySelectsTargetEntrySegment() {
    const auto army = makeArmy(0, 1, 20);
    const auto path =
        game::calculateNativeArmyPath(army, sourcePoint, targetPoint);
    const auto point =
        game::calculateNativeArmyPoint(army, sourcePoint, targetPoint);
    return expect(static_cast<bool>(path) && static_cast<bool>(point),
                  "GetArmyPath/GetArmyPoint succeed at the target boundary")
        && expect(path.path.segment == game::NativeArmyPathSegment::target_entry
                      && point.segment == game::NativeArmyPathSegment::target_entry,
                  "progress == +0x20 - +0x24 belongs to target-entry segment")
        && expect(near(point.progressFraction, 0.0F)
                      && near(point.point.x, path.path.startX)
                      && near(point.point.y, path.path.startY),
                  "target-entry segment begins at the target side of the road");
}

bool testGetArmyPointInterpolatesTargetEntryAndEndsAtBaseCenter() {
    const auto halfwayArmy = makeArmy(0, 1, 25);
    const auto halfway =
        game::calculateNativeArmyPoint(halfwayArmy, sourcePoint, targetPoint);
    const auto finalArmy = makeArmy(0, 1, 30);
    const auto finalPoint =
        game::calculateNativeArmyPoint(finalArmy, sourcePoint, targetPoint);
    return expect(static_cast<bool>(halfway) && static_cast<bool>(finalPoint),
                  "target-entry interpolation succeeds")
        && expect(near(halfway.progressFraction, 0.5F)
                      && near(halfway.point.x, 432.0F)
                      && near(halfway.point.y, 212.0F),
                  "target segment fraction divides by +0x24")
        && expect(near(finalPoint.progressFraction, 1.0F)
                      && near(finalPoint.point.x, 432.0F)
                      && near(finalPoint.point.y, 192.0F),
                  "progressLimit reaches the target base center");
}

bool testNegativeProgressReturnsGetArmyPathStartWithoutDestination() {
    auto army = makeArmy(0, -1, -1);
    army.nextBaseIndex = -1;
    const auto path =
        game::calculateNativeArmyPath(army, sourcePoint, sourcePoint);
    const auto point =
        game::calculateNativeArmyPoint(army, sourcePoint, sourcePoint);
    return expect(static_cast<bool>(path) && static_cast<bool>(point),
                  "negative progress resolves the source path without destination +0x14 or chain +0x18")
        && expect(path.path.segment == game::NativeArmyPathSegment::source_exit
                      && near(point.point.x, 272.0F)
                      && near(point.point.y, 192.0F)
                      && near(point.point.x, path.path.startX)
                      && near(point.point.y, path.path.startY)
                      && near(point.progressFraction, 0.0F),
                  "stationary GetArmyPoint returns the source base center");
}

bool testMapRouteRuntimeResolvesLiveArmyPointFromOwnedRows() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 1;
    map.bases[1].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(map, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.configureArmySlot(0, 0, 0),
                "MapRouteRuntime allocates the native army route row")) return false;

    auto words = runtime.armyRecordRawWords(0);
    if (!expect(words.has_value(), "configured army row is readable")) return false;
    (*words)[0] = 0;
    (*words)[1] = -1;
    (*words)[2] = 5;
    (*words)[3] = 0;
    (*words)[4] = 0;
    (*words)[5] = 1;
    (*words)[6] = 1;
    (*words)[7] = 15;
    (*words)[8] = 30;
    (*words)[9] = 10;
    if (!expect(runtime.restoreArmyRecordRawWords(0, *words),
                "native route and progress words are installed")) return false;

    const auto point = runtime.nativeArmyPoint(0);
    return expect(static_cast<bool>(point),
                  "MapRouteRuntime resolves GetArmyPoint from its live BASE_DATA and ARMY_DATA")
        && expect(point.segment == game::NativeArmyPathSegment::road_middle
                      && near(point.point.x, 352.0F)
                      && near(point.point.y, 191.5F),
                  "the owned runtime returns the middle-segment native map position");
}

bool testInvalidNativeSelectorsAndThresholdsAreRejected() {
    const auto badDirection = game::calculateNativeArmyPoint(
        makeArmy(4, 1, 5), sourcePoint, targetPoint);
    const auto badChain = game::calculateNativeArmyPoint(
        makeArmy(1, 4, 10), sourcePoint, targetPoint);
    const auto zeroMiddle = game::calculateNativeArmyPoint(
        makeArmy(1, 1, 5, 10, 5), sourcePoint, targetPoint);
    return expect(badDirection.status ==
                      game::NativeArmyPathStatus::invalid_direction_selector,
                  "direction selectors outside 0..3 are rejected")
        && expect(badChain.status ==
                      game::NativeArmyPathStatus::invalid_chain_selector,
                  "chain selectors outside 0..3 are rejected")
        && expect(static_cast<bool>(zeroMiddle)
                      && zeroMiddle.segment ==
                         game::NativeArmyPathSegment::target_entry
                      && near(zeroMiddle.progressFraction, 0.0F),
                  "when the middle interval is empty, native branch order skips it and selects target entry");
}

} // namespace

int main() {
    const bool passed =
        testGetArmyPathSourceSegmentEndpoints()
        && testGetArmyPointInterpolatesSourceSegment()
        && testEqualityAtSegmentSpanSelectsMiddleSegment()
        && testGetArmyPointInterpolatesMiddleRoadSegment()
        && testEqualityAtTargetBoundarySelectsTargetEntrySegment()
        && testGetArmyPointInterpolatesTargetEntryAndEndsAtBaseCenter()
        && testNegativeProgressReturnsGetArmyPathStartWithoutDestination()
        && testMapRouteRuntimeResolvesLiveArmyPointFromOwnedRows()
        && testInvalidNativeSelectorsAndThresholdsAreRejected();
    if (passed) {
        std::cout << "All GetArmyPath/GetArmyPoint geometry tests passed\n";
    }
    return passed ? 0 : 1;
}
