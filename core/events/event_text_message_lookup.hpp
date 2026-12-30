#pragma once

#include "event_map_message_lookup.hpp"
#include "../resources/event_text_localization.hpp"

#include <cstdint>

namespace hills_and_rivers::events {

struct EventTextMessageResolution {
    EventMessageVectorResult messageVector{};
    resources::EventTextStringLookupResult localizedText{};

    [[nodiscard]] bool resolved() const noexcept {
        return messageVector.status == EventMessageVectorStatus::resolved &&
               static_cast<bool>(localizedText);
    }
};

// Mirrors the EventText half of the native chain:
// EventData.field1 -> Event::Map::getMessageId -> table selector/key ->
// EventText::getText -> the corresponding English .strings dictionary.
// Only creator vectors and table selectors backed by confirmed data are used.
[[nodiscard]] inline EventTextMessageResolution resolveEventTextMessage(
    std::int32_t mode,
    std::int32_t mapIndex,
    std::int32_t messageIndex,
    const resources::EventTextLocalizationCatalog& localization) {
    EventTextMessageResolution result{};
    result.messageVector = lookupEventMapMessageId(
        mode, mapIndex, messageIndex);

    if (result.messageVector.status == EventMessageVectorStatus::resolved) {
        result.localizedText = localization.lookup(
            result.messageVector.pair.tableSelector,
            result.messageVector.pair.resourceKey);
    }
    return result;
}

} // namespace hills_and_rivers::events
