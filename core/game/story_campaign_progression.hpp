#pragma once
#include <cstddef>
#include <cstdint>
namespace hills_and_rivers::game {
enum class StoryCampaignResultAction {
    next_stage,
    show_congratulations,
    campaign_complete,
    exit_after_result,
    invalid_stage
};
[[nodiscard]] constexpr StoryCampaignResultAction
resolveStoryCampaignResultAction(
    bool victory,
    bool campaignComplete,
    std::int32_t stageIndex,
    std::size_t stageCount) noexcept {
    if (stageCount == 0u || stageIndex < 0 ||
        static_cast<std::size_t>(stageIndex) >= stageCount) {
        return StoryCampaignResultAction::invalid_stage;
    }
    if (!victory) return StoryCampaignResultAction::exit_after_result;
    if (campaignComplete) return StoryCampaignResultAction::campaign_complete;
    if (static_cast<std::size_t>(stageIndex) + 1u >= stageCount) {
        return StoryCampaignResultAction::show_congratulations;
    }
    return StoryCampaignResultAction::next_stage;
}
} // namespace hills_and_rivers::game
