#include "../../core/game/base_dispatch_runtime.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>

using namespace hills_and_rivers::game;

namespace {

bool expect(bool value, const std::string& message) {
    if (!value) std::cerr << "[FAIL] " << message << '\n';
    return value;
}

bool testAllFiveConstructorSlotsAreZero() {
    BaseDispatchRuntime runtime{};
    for (std::int32_t base = 0; base < static_cast<std::int32_t>(kBaseCount); ++base) {
        for (std::int32_t state = 0;
             state < static_cast<std::int32_t>(kBaseDispatchSlotCount); ++state) {
            if (!expect(runtime.dispatchPool(base, state) ==
                            std::optional<std::int32_t>{0}
                        && runtime.pendingSendAmount(base, state) ==
                            std::optional<std::int32_t>{0},
                        "all five constructor slots in both BASE_DATA arrays start at zero")) {
                return false;
            }
        }
    }
    return true;
}

bool testSetAndReadAllFiveRawSlots() {
    BaseDispatchRuntime runtime{};
    for (std::int32_t state = 0;
         state < static_cast<std::int32_t>(kBaseDispatchSlotCount); ++state) {
        if (!expect(runtime.setDispatchPool(7, state, 100 + state)
                        && runtime.setPendingSendAmount(7, state, 200 + state),
                    "all five raw slots accept values")) return false;
    }
    const auto* record = runtime.base(7);
    return expect(record != nullptr
                      && record->dispatchPool ==
                          std::array<std::int32_t, 5>{{100, 101, 102, 103, 104}}
                      && record->pendingSendAmount ==
                          std::array<std::int32_t, 5>{{200, 201, 202, 203, 204}},
                  "all five raw pool and pending words round-trip in order");
}

bool testReserveTrueCommitSubtractsAndClearsMatchingPendingAmount() {
    BaseDispatchRuntime runtime{};
    if (!expect(runtime.setDispatchPool(9, 2, 100)
                    && runtime.setPendingSendAmount(9, 2, 37)
                    && runtime.setDispatchPool(9, 1, 80)
                    && runtime.setPendingSendAmount(9, 1, 12)
                    && runtime.setDispatchPool(8, 2, 60),
                "dispatch accounting fixtures must be stored")) return false;

    ArmyRouteState army{};
    army.ownerStateIndex = 2;
    army.sourceBaseIndex = 9;
    army.soldierCount = 35;
    const auto status = commitArmyDispatchAccounting(runtime, army);
    return expect(status == ArmyDispatchAccountingStatus::success,
                  "valid reserve=true dispatch accounting succeeds")
        && expect(runtime.dispatchPool(9, 2) == std::optional<std::int32_t>{65}
                      && runtime.pendingSendAmount(9, 2) ==
                         std::optional<std::int32_t>{0},
                  "commit subtracts army amount and clears the matching pending send")
        && expect(runtime.dispatchPool(9, 1) == std::optional<std::int32_t>{80}
                      && runtime.pendingSendAmount(9, 1) ==
                         std::optional<std::int32_t>{12}
                      && runtime.dispatchPool(8, 2) ==
                         std::optional<std::int32_t>{60},
                  "other owners and bases remain untouched");
}

bool testDispatchCommitValidatesBaseAndFactionOwnerAtomically() {
    BaseDispatchRuntime runtime{};
    if (!expect(runtime.setDispatchPool(3, 1, 50)
                    && runtime.setPendingSendAmount(3, 1, 13),
                "invalid-case baseline must be stored")) return false;

    ArmyRouteState invalidBase{};
    invalidBase.ownerStateIndex = 1;
    invalidBase.sourceBaseIndex = 100;
    invalidBase.soldierCount = 20;
    const auto badBase = commitArmyDispatchAccounting(runtime, invalidBase);

    ArmyRouteState invalidOwner{};
    invalidOwner.ownerStateIndex = 4;
    invalidOwner.sourceBaseIndex = 3;
    invalidOwner.soldierCount = 20;
    const auto badOwner = commitArmyDispatchAccounting(runtime, invalidOwner);

    return expect(badBase == ArmyDispatchAccountingStatus::invalid_source_base
                      && badOwner == ArmyDispatchAccountingStatus::invalid_owner_state,
                  "dispatch commit rejects invalid source and non-faction owner indices")
        && expect(runtime.dispatchPool(3, 1) == std::optional<std::int32_t>{50}
                      && runtime.pendingSendAmount(3, 1) ==
                         std::optional<std::int32_t>{13},
                  "invalid dispatch commit leaves all BASE_DATA words unchanged");
}

bool testNativeWordSubtractWrapsWithoutSignedOverflow() {
    BaseDispatchRuntime runtime{};
    if (!expect(runtime.setDispatchPool(0, 0, (-2147483647 - 1)),
                "wraparound baseline must be stored")) return false;
    ArmyRouteState army{};
    army.ownerStateIndex = 0;
    army.sourceBaseIndex = 0;
    army.soldierCount = 1;
    const auto status = commitArmyDispatchAccounting(runtime, army);
    return expect(status == ArmyDispatchAccountingStatus::success
                      && runtime.dispatchPool(0, 0) ==
                         std::optional<std::int32_t>{2147483647},
                  "32-bit native subtraction wraps at the signed word boundary");
}

} // namespace

int main() {
    const bool passed =
        testAllFiveConstructorSlotsAreZero()
        && testSetAndReadAllFiveRawSlots()
        && testReserveTrueCommitSubtractsAndClearsMatchingPendingAmount()
        && testDispatchCommitValidatesBaseAndFactionOwnerAtomically()
        && testNativeWordSubtractWrapsWithoutSignedOverflow();

    if (!passed) return 1;
    std::cout << "[PASS] 5 BaseDispatchRuntime test groups\n";
    return 0;
}
