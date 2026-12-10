#include "../../core/game/directional_reservations.hpp"

#include <array>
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

bool reserveAll(
    game::DirectionReservationMasks& masks,
    std::initializer_list<std::pair<std::int32_t, std::int32_t>> requests)
{
    for (const auto& request : requests) {
        if (!masks.reserve(request.first, request.second)) return false;
    }
    return true;
}

bool testMapLoadStartsWithEmptyMasks() {
    game::DirectionReservationMasks masks{};
    const auto& raw = masks.rawMasks();
    return expect(raw == game::DirectionReservationMasks::Storage{{0, 0, 0, 0}},
                  "all four runtime reservation words start at zero")
        && expect(masks.isReserved(0, 0) == std::optional<bool>{false}
                      && masks.isReserved(3, 3) == std::optional<bool>{false},
                  "zero-initialized owner bits are clear");
}

bool testOwnersAndDirectionsAreIndependent() {
    game::DirectionReservationMasks masks{};
    if (!expect(masks.reserve(0, 0) && masks.reserve(0, 2)
                    && masks.reserve(1, 1) && masks.reserve(3, 3),
                "valid owner bits must be reservable")) {
        return false;
    }

    const auto& raw = masks.rawMasks();
    return expect(raw[0] == ((std::uint32_t{1} << 0) |
                             (std::uint32_t{1} << 2))
                      && raw[1] == (std::uint32_t{1} << 1)
                      && raw[2] == 0
                      && raw[3] == (std::uint32_t{1} << 3),
                  "each direction stores a separate owner bitfield")
        && expect(masks.isReserved(0, 0) == std::optional<bool>{true}
                      && masks.isReserved(0, 1) == std::optional<bool>{false}
                      && masks.isReserved(1, 1) == std::optional<bool>{true}
                      && masks.isReserved(3, 3) == std::optional<bool>{true},
                  "queries read only the requested direction and owner bit");
}

bool testArrivalReleasePreservesOtherBits() {
    game::DirectionReservationMasks masks{};
    if (!expect(reserveAll(masks, {{2, 0}, {2, 1}, {2, 3}, {1, 1}}),
                "fixture reservations must be accepted")) {
        return false;
    }

    if (!expect(masks.release(2, 1), "valid arrival release must succeed")) {
        return false;
    }

    return expect(masks.rawMasks()[2] ==
                      ((std::uint32_t{1} << 0) | (std::uint32_t{1} << 3)),
                  "arrival clears only the arriving owner's bit")
        && expect(masks.rawMasks()[1] == (std::uint32_t{1} << 1),
                  "arrival leaves other directions untouched");
}

bool testCarryClearAndMapReset() {
    game::DirectionReservationMasks masks{};
    if (!expect(reserveAll(masks, {{0, 0}, {0, 1}, {2, 3}}),
                "fixture reservations must be accepted")) {
        return false;
    }

    if (!expect(masks.clearDirection(0), "carry cleanup clears valid direction")) {
        return false;
    }
    if (!expect(masks.rawMasks()[0] == 0
                    && masks.rawMasks()[2] == (std::uint32_t{1} << 3),
                "whole-word clear affects only the selected direction")) {
        return false;
    }

    masks.clearAll();
    return expect(masks.rawMasks() ==
                      game::DirectionReservationMasks::Storage{{0, 0, 0, 0}},
                  "map-load reset clears all four direction words");
}

bool testRejectsInvalidIndicesWithoutMutation() {
    game::DirectionReservationMasks masks{};
    if (!expect(masks.reserve(1, 2), "valid fixture reservation must succeed")) {
        return false;
    }
    const auto before = masks.rawMasks();

    const bool invalidQueries =
        !masks.isReserved(-1, 0).has_value()
        && !masks.isReserved(4, 0).has_value()
        && !masks.isReserved(0, -1).has_value()
        && !masks.isReserved(0, 4).has_value();
    const bool invalidWrites =
        !masks.reserve(-1, 0) && !masks.reserve(0, 4)
        && !masks.release(4, 1) && !masks.release(1, -1)
        && !masks.clearDirection(4);

    return expect(invalidQueries, "invalid query indices return nullopt")
        && expect(invalidWrites, "invalid mutation indices return false")
        && expect(masks.rawMasks() == before,
                  "rejected indices must not mutate any reservation word");
}

bool testRawSnapshotRestorePreservesUnknownBits() {
    const game::DirectionReservationMasks::Storage raw{{
        0x80000005u, 0x40000002u, 0x20000004u, 0x10000008u
    }};
    game::DirectionReservationMasks masks(raw);
    if (!expect(masks.rawMasks() == raw,
                "raw constructor must preserve all 32 bits in each word")) {
        return false;
    }

    if (!expect(masks.release(0, 0), "snapshot fixture owner bit must clear")) {
        return false;
    }
    const auto afterKnownBitClear = masks.rawMasks();
    if (!expect(afterKnownBitClear[0] == 0x80000004u,
                "owner-bit clearing must preserve unrelated high/unknown bits")) {
        return false;
    }

    masks.restoreRawMasks(raw);
    return expect(masks.rawMasks() == raw,
                  "raw restore must round-trip the exact four-word snapshot");
}

} // namespace

int main() {
    const bool passed =
        testMapLoadStartsWithEmptyMasks()
        && testOwnersAndDirectionsAreIndependent()
        && testArrivalReleasePreservesOtherBits()
        && testCarryClearAndMapReset()
        && testRejectsInvalidIndicesWithoutMutation()
        && testRawSnapshotRestorePreservesUnknownBits();

    if (!passed) return 1;
    std::cout << "[PASS] 6 DirectionReservationMasks test groups\n";
    return 0;
}
