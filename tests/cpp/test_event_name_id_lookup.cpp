#include "../../core/events/event_name_id_lookup.hpp"
#include "../../core/events/event_map_message_lookup.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

using hills_and_rivers::events::EventNameIdKey;
using hills_and_rivers::events::EventNameIdLookupStatus;
using hills_and_rivers::events::lookupEventNameId;
using hills_and_rivers::events::resolveEventTextNameId;

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool sameKey(
    const std::optional<EventNameIdKey>& actual,
    std::int32_t mode,
    std::int32_t mapIndex) {
    return actual.has_value() &&
           *actual == EventNameIdKey{mode, mapIndex};
}

bool testAllStoryVectorsMatchTheNativeTables() {
    const std::vector<std::vector<std::int32_t>> expected{
        {-1, 7, 0, 1, 8},
        {-1, 0, 7},
        {-1, 7, 0, 10},
        {-1, 2, 9, 0, 7, 3, 9, 10},
        {-1, 2, 3, 0, 7},
        {-1, 7, 0, 2, 3, 1, 9},
        {-1, 0, 1, 2, 9, 3, 10},
        {-1, 3, 10, 0, 4, 5, 7},
        {-1, 1, 3, 10, 0, 6, 6, 7, 10, 5, 4},
        {-1, 0, 1, 6, 4, 5, 7, 10, 8, 7, 10, 8, 3}
    };

    for (std::size_t stage = 0; stage < expected.size(); ++stage) {
        for (std::size_t field2 = 0; field2 < expected[stage].size(); ++field2) {
            const auto result = lookupEventNameId(
                0,
                static_cast<std::int32_t>(stage),
                static_cast<std::int32_t>(field2));
            if (!expect(result.status == EventNameIdLookupStatus::resolved
                            && sameKey(result.selectedKey, 0,
                                       static_cast<std::int32_t>(stage))
                            && result.nameId == expected[stage][field2]
                            && result.vectorLength == expected[stage].size(),
                        "Story name-ID table value/length mismatch at stage " +
                            std::to_string(stage) + ", field2 " +
                            std::to_string(field2))) {
                return false;
            }
        }
    }

    return expect(
        lookupEventNameId(0, 9, 12).nameId == std::optional<std::int32_t>{3},
        "Story stage 9 retains its thirteen-entry vector tail");
}

bool testTutorialAndEpilogueUseTheirExactKeys() {
    const auto tutorialFirst = lookupEventNameId(2, 0, 0);
    const auto tutorialLast = lookupEventNameId(2, 0, 1);
    const auto tutorialMissing = lookupEventNameId(2, 1, 0);
    if (!expect(tutorialFirst.nameId == std::optional<std::int32_t>{-1}
                    && tutorialLast.nameId == std::optional<std::int32_t>{7}
                    && sameKey(tutorialLast.selectedKey, 2, 0),
                "Tutorial key (2,0) retains [-1,7]")) {
        return false;
    }
    if (!expect(tutorialMissing.status ==
                    EventNameIdLookupStatus::unregistered_key
                    && sameKey(tutorialMissing.selectedKey, 2, 1),
                "Tutorial does not borrow its vector for other map indices")) {
        return false;
    }

    const auto epilogue = lookupEventNameId(3, 987, 1);
    return expect(epilogue.status == EventNameIdLookupStatus::resolved
                      && epilogue.nameId == std::optional<std::int32_t>{6}
                      && sameKey(epilogue.selectedKey, 3, 0),
                  "Epilogue forces key (3,0), regardless of the passed map index");
}

bool testFreeMapRoutingMatchesBothNativeBitMasks() {
    const std::array<std::int32_t, 40> expectedKeys{{
        0, 0, 0, 0, 0, 0, 0, 0, 0, 9,
        99, 11, 99, 99, 99, 99, 16, 17, 18, 19,
        99, 21, 22, 23, 24, 25, 99, 99, 99, 29,
        30, 31, 32, 33, 34, 99, 36, 37, 99, 39
    }};

    for (std::size_t map = 0; map < expectedKeys.size(); ++map) {
        const auto result = lookupEventNameId(
            1, static_cast<std::int32_t>(map), 1);
        if (!expect(result.status == EventNameIdLookupStatus::resolved
                        && sameKey(result.selectedKey, 1, expectedKeys[map]),
                    "Free Map mask routing mismatch for map ID " +
                        std::to_string(map))) {
            return false;
        }
    }

    return true;
}

bool testFreeMapFallbackAndExtendedVectorLengths() {
    const auto fallback10 = lookupEventNameId(1, 10, 11);
    const auto fallback35 = lookupEventNameId(1, 35, 11);
    const auto map29End = lookupEventNameId(1, 29, 13);
    const auto map31End = lookupEventNameId(1, 31, 12);
    const auto map29Out = lookupEventNameId(1, 29, 14);
    const auto map31Out = lookupEventNameId(1, 31, 13);

    return expect(fallback10.nameId == std::optional<std::int32_t>{10}
                      && sameKey(fallback10.selectedKey, 1, 99)
                      && fallback35.nameId == std::optional<std::int32_t>{10}
                      && sameKey(fallback35.selectedKey, 1, 99),
                  "maps without dedicated Free Map vectors use key (1,99)")
        && expect(map29End.nameId == std::optional<std::int32_t>{12}
                      && map29End.vectorLength == 14
                      && sameKey(map29End.selectedKey, 1, 29)
                      && map31End.nameId == std::optional<std::int32_t>{11}
                      && map31End.vectorLength == 13
                      && sameKey(map31End.selectedKey, 1, 31),
                  "Free Map 29 and 31 retain their distinct extended vector lengths")
        && expect(map29Out.status ==
                      EventNameIdLookupStatus::field2_out_of_range
                      && map29Out.vectorLength == 14
                      && map31Out.status ==
                      EventNameIdLookupStatus::field2_out_of_range
                      && map31Out.vectorLength == 13,
                  "portable vector indexing rejects indexes beyond native table bounds");
}

bool testNegativeField2SentinelAndPortableBoundsChecks() {
    const auto sentinel = lookupEventNameId(5, 32, -1);
    const auto storyOut = lookupEventNameId(0, 0, 5);
    const auto commonOut = lookupEventNameId(1, 0, 12);

    return expect(sentinel.status == EventNameIdLookupStatus::no_name
                      && sentinel.nameId == std::optional<std::int32_t>{-1}
                      && !sentinel.selectedKey.has_value(),
                  "negative field2 returns -1 before mode/map dictionary lookup")
        && expect(storyOut.status ==
                      EventNameIdLookupStatus::field2_out_of_range
                      && sameKey(storyOut.selectedKey, 0, 0)
                      && storyOut.vectorLength == 5,
                  "Story vector bounds are checked before portable indexing")
        && expect(commonOut.status ==
                      EventNameIdLookupStatus::field2_out_of_range
                      && sameKey(commonOut.selectedKey, 1, 0)
                      && commonOut.vectorLength == 12,
                  "shared Free Map vector bounds are checked before portable indexing");
}

bool testUnregisteredNetworkKeysAndInvalidFreeMapIdsStayExplicit() {
    const auto network = lookupEventNameId(5, 32, 1);
    const auto freeMap = lookupEventNameId(1, 32, 1);
    const auto aboveRange = lookupEventNameId(1, 40, 0);
    const auto belowRange = lookupEventNameId(1, -1, 0);
    const auto genericMissing = lookupEventNameId(0, 10, 0);

    return expect(network.status == EventNameIdLookupStatus::unregistered_key
                      && sameKey(network.selectedKey, 5, 32)
                      && !network.nameId.has_value(),
                  "Network selector 5 requests its absent key instead of aliasing Free Map")
        && expect(freeMap.status == EventNameIdLookupStatus::resolved
                      && sameKey(freeMap.selectedKey, 1, 32)
                      && freeMap.nameId == std::optional<std::int32_t>{0},
                  "the corresponding Free Map selector 1 key remains registered")
        && expect(aboveRange.status ==
                      EventNameIdLookupStatus::invalid_free_map_index
                      && belowRange.status ==
                      EventNameIdLookupStatus::invalid_free_map_index,
                  "Free Map lookup rejects IDs outside the proven 0..39 launch domain")
        && expect(genericMissing.status ==
                      EventNameIdLookupStatus::unregistered_key
                      && sameKey(genericMissing.selectedKey, 0, 10),
                  "unregistered generic mode/map pairs stay explicit");
}

bool testEventTextNameOverridesUseField1SeparatelyFromField2() {
    const auto map7 = resolveEventTextNameId(1, 7, 17, 2);
    const auto map8 = resolveEventTextNameId(1, 8, 6, 1);
    const auto map9Id7 = resolveEventTextNameId(1, 9, 0, 8);
    const auto map9Id10 = resolveEventTextNameId(1, 9, 0, 11);
    const auto map9Id8 = resolveEventTextNameId(1, 9, 0, 9);
    const auto map29 = resolveEventTextNameId(1, 29, 0, 10);
    const auto map31 = resolveEventTextNameId(1, 31, 115, 2);
    const auto untouched = resolveEventTextNameId(1, 32, 42, 4);
    const auto unknown = resolveEventTextNameId(5, 32, 115, 2);

    return expect(map7.rawLookup.nameId == std::optional<std::int32_t>{1}
                      && map7.finalNameId == std::optional<std::int32_t>{17}
                      && map7.overrideApplied,
                  "map 7 forces name ID 17 for field1 17 or 15")
        && expect(map8.rawLookup.nameId == std::optional<std::int32_t>{0}
                      && map8.finalNameId == std::optional<std::int32_t>{16}
                      && map8.overrideApplied,
                  "map 8 forces name ID 16 for field1 8 or 6")
        && expect(map9Id7.rawLookup.nameId == std::optional<std::int32_t>{7}
                      && map9Id7.finalNameId == std::optional<std::int32_t>{13}
                      && map9Id10.finalNameId == std::optional<std::int32_t>{14}
                      && map9Id8.finalNameId == std::optional<std::int32_t>{15},
                  "map 9 remaps raw name IDs 7/10/8 to 13/14/15")
        && expect(map29.rawLookup.nameId == std::optional<std::int32_t>{9}
                      && map29.finalNameId == std::optional<std::int32_t>{12},
                  "map 29 remaps raw name ID 9 to 12")
        && expect(map31.rawLookup.nameId == std::optional<std::int32_t>{1}
                      && map31.finalNameId == std::optional<std::int32_t>{15}
                      && map31.overrideApplied,
                  "map 31 forces name ID 15 for field1 115 or 113")
        && expect(untouched.rawLookup.nameId == std::optional<std::int32_t>{3}
                      && untouched.finalNameId == std::optional<std::int32_t>{3}
                      && !untouched.overrideApplied,
                  "unlisted map/field1 combinations preserve the raw name ID")
        && expect(unknown.rawLookup.status ==
                      EventNameIdLookupStatus::unregistered_key
                      && !unknown.finalNameId.has_value(),
                  "failed dictionary lookups do not fabricate final name IDs");
}

bool testFreeMap32WarInfoInitialSelectorResolvesNativeGameKey70() {
    using namespace hills_and_rivers::events;
    const auto initial = lookupEventMapMessageId(1, 32, 100);
    const auto empty = lookupEventMapMessageId(1, 32, 99);
    const auto unsupportedMap = lookupEventMapMessageId(1, 31, 100);
    const auto unsupportedMode = lookupEventMapMessageId(0, 32, 100);

    return expect(
            initial.status == EventMessageVectorStatus::resolved
                && initial.selectedKey == std::optional<EventNameIdKey>{
                    EventNameIdKey{1, 32}}
                && initial.pair.tableSelector == 0
                && initial.pair.resourceKey == 70,
            "Free Map 32 GameStart selector100 resolves Event::Data pair {0,70}")
        && expect(
            empty.status == EventMessageVectorStatus::no_message
                && empty.pair.resourceKey == -1,
            "an untouched native message-vector index remains an empty pair")
        && expect(
            unsupportedMap.status ==
                EventMessageVectorStatus::unsupported_creator_vector,
            "WarInfo does not borrow the Free Map 32 vector for another map")
        && expect(
            unsupportedMode.status ==
                EventMessageVectorStatus::unsupported_mode,
            "WarInfo does not reinterpret an unconfirmed mode as Free Map");
}

} // namespace

int main() {
    const bool passed =
        testAllStoryVectorsMatchTheNativeTables()
        && testTutorialAndEpilogueUseTheirExactKeys()
        && testFreeMapRoutingMatchesBothNativeBitMasks()
        && testFreeMapFallbackAndExtendedVectorLengths()
        && testNegativeField2SentinelAndPortableBoundsChecks()
        && testUnregisteredNetworkKeysAndInvalidFreeMapIdsStayExplicit()
        && testEventTextNameOverridesUseField1SeparatelyFromField2()
        && testFreeMap32WarInfoInitialSelectorResolvesNativeGameKey70();

    if (!passed) return 1;
    std::cout << "[PASS] 8 EventText/name-ID and WarInfo message lookup test groups\n";
}
