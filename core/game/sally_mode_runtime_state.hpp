#pragma once

#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

struct SallyModeRawFields {
    SallyModeRawFields() = default;

    SallyModeRawFields(
        std::optional<std::int32_t> selectedBase,
        std::optional<std::uint8_t> mode,
        std::optional<std::int32_t> activeState,
        std::optional<std::int32_t> provisionalArmy,
        std::optional<std::int32_t> teleporterArmy,
        std::optional<std::uint8_t> byteA61C = std::nullopt,
        std::optional<std::uint8_t> byteA6C8 = std::nullopt,
        std::optional<std::int32_t> wordA6AC = std::nullopt) noexcept
        : selectedBaseIndex(selectedBase),
          modeFlag(mode),
          activeStateIndex(activeState),
          provisionalArmyIndex(provisionalArmy),
          teleporterArmyIndex(teleporterArmy),
          rawByteA61C(byteA61C),
          rawByteA6C8(byteA6C8),
          rawWordA6AC(wordA6AC) {}

    std::optional<std::int32_t> selectedBaseIndex;    // Game +0xA620
    std::optional<std::uint8_t> modeFlag;             // Game +0xA698
    std::optional<std::int32_t> activeStateIndex;     // Game +0xA7E8
    std::optional<std::int32_t> provisionalArmyIndex; // Game +0xABB8
    std::optional<std::int32_t> teleporterArmyIndex;  // Game +0xABBC
    // Raw settlement-only fields; native offsets are known, semantic names are not.
    std::optional<std::uint8_t> rawByteA61C;           // Game +0xA61C
    std::optional<std::uint8_t> rawByteA6C8;           // Game +0xA6C8
    std::optional<std::int32_t> rawWordA6AC;           // Game +0xA6AC
};

class SallyModeRuntimeState {
public:
    using RawFields = SallyModeRawFields;

    [[nodiscard]] const RawFields& rawFields() const noexcept {
        return fields_;
    }

    void restoreRawFields(const RawFields& fields) noexcept {
        fields_ = fields;
    }

    void setSelectedBaseIndex(std::int32_t value) noexcept {
        fields_.selectedBaseIndex = value;
    }

    void setModeFlag(std::uint8_t value) noexcept {
        fields_.modeFlag = value;
    }

    void setActiveStateIndex(std::int32_t value) noexcept {
        fields_.activeStateIndex = value;
    }

    void setProvisionalArmyIndex(std::int32_t value) noexcept {
        fields_.provisionalArmyIndex = value;
    }

    void setTeleporterArmyIndex(std::int32_t value) noexcept {
        fields_.teleporterArmyIndex = value;
    }

    // Native IsSallyBase(baseIndex). The caller resolves the BASE_DATA
    // owner and both STATE_DATA teamIndex values explicitly. Team equality,
    // not raw owner equality, determines whether the owners share a team.
    [[nodiscard]] bool isSallyBase(
        std::int32_t candidateBaseIndex,
        std::int32_t baseOwnerStateIndex,
        std::int32_t baseOwnerTeamIndex,
        std::int32_t activeStateTeamIndex) const noexcept
    {
        if (candidateBaseIndex < 0 ||
            baseOwnerStateIndex == -1 ||
            !fields_.modeFlag.has_value() ||
            *fields_.modeFlag == 0 ||
            !fields_.selectedBaseIndex.has_value() ||
            !fields_.activeStateIndex.has_value() ||
            *fields_.activeStateIndex < 0) {
            return false;
        }
        return *fields_.selectedBaseIndex == candidateBaseIndex &&
            baseOwnerTeamIndex == activeStateTeamIndex;
    }

    [[nodiscard]] bool clearModeFlagAfterManualSend() noexcept {
        return clearModeFlag();
    }

    [[nodiscard]] bool clearModeFlagAfterCancel() noexcept {
        return clearModeFlag();
    }

    [[nodiscard]] bool transferProvisionalArmyToTeleporter() noexcept {
        if (!fields_.provisionalArmyIndex.has_value() ||
            *fields_.provisionalArmyIndex < 0 ||
            !fields_.modeFlag.has_value()) {
            return false;
        }
        fields_.teleporterArmyIndex = *fields_.provisionalArmyIndex;
        fields_.provisionalArmyIndex = -1;
        fields_.modeFlag = 0;
        return true;
    }

    [[nodiscard]] bool clearTeleporterArmyAfterArrival() noexcept {
        if (!fields_.teleporterArmyIndex.has_value()) return false;
        fields_.teleporterArmyIndex = -1;
        return true;
    }

private:
    [[nodiscard]] bool clearModeFlag() noexcept {
        if (!fields_.modeFlag.has_value()) return false;
        fields_.modeFlag = 0;
        return true;
    }

    RawFields fields_{};
};

} // namespace hills_and_rivers::game
