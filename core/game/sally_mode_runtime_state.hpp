#pragma once

#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

struct SallyModeRawFields {
    std::optional<std::int32_t> selectedBaseIndex;    // Game +0xA620
    std::optional<std::uint8_t> modeFlag;             // Game +0xA698
    std::optional<std::int32_t> activeStateIndex;     // Game +0xA7E8
    std::optional<std::int32_t> provisionalArmyIndex; // Game +0xABB8
    std::optional<std::int32_t> teleporterArmyIndex;  // Game +0xABBC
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
