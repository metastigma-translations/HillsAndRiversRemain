#pragma once

#include "binary_plist_string_table.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace hills_and_rivers::resources {

enum class ItemLocalizationTableStatus {
    not_attempted,
    loaded,
    io_error,
    invalid_plist
};

struct ItemLocalizationLoadReport {
    ItemLocalizationTableStatus names{ItemLocalizationTableStatus::not_attempted};
    ItemLocalizationTableStatus descriptions{ItemLocalizationTableStatus::not_attempted};

    [[nodiscard]] bool ready() const noexcept {
        return names == ItemLocalizationTableStatus::loaded &&
            descriptions == ItemLocalizationTableStatus::loaded;
    }
};

enum class ItemLocalizationLookupStatus {
    resolved,
    invalid_item_id,
    name_table_not_loaded,
    description_table_not_loaded,
    name_key_not_found,
    description_key_not_found
};

struct ItemLocalizationResult {
    ItemLocalizationLookupStatus status{
        ItemLocalizationLookupStatus::invalid_item_id};
    std::int32_t itemId{-1};
    std::int32_t descriptionKey{-1};
    std::optional<std::string_view> name{};
    std::optional<std::string_view> descriptionTemplate{};
    bool descriptionHasUnresolvedNativeMacro{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ItemLocalizationLookupStatus::resolved &&
            name.has_value() && descriptionTemplate.has_value();
    }

    [[nodiscard]] bool descriptionReadyForPresentation() const noexcept {
        return descriptionTemplate.has_value() &&
            !descriptionHasUnresolvedNativeMacro;
    }
};

// Object::Item::name(int) indexes Item.strings by the complete 0..29 item ID.
// Object::Item::text(int) selects ItemText.strings by itemID modulo ten,
// then performs item-specific macro replacement. The portable catalog keeps
// the original template distinct from a fully substituted description: callers
// must not display [sec]/[rate]/[num] placeholders as though they were values.
class ItemLocalizationCatalog final {
public:
    [[nodiscard]] ItemLocalizationLoadReport loadEnglishDirectory(
        const std::filesystem::path& englishLprojDirectory) {
        report_.names = loadFile(
            names_, englishLprojDirectory / "Item.strings");
        report_.descriptions = loadFile(
            descriptions_, englishLprojDirectory / "ItemText.strings");
        return report_;
    }

    [[nodiscard]] ItemLocalizationTableStatus loadNameBytes(
        const std::vector<std::uint8_t>& bytes) {
        report_.names = loadBytes(names_, bytes);
        return report_.names;
    }

    [[nodiscard]] ItemLocalizationTableStatus loadDescriptionBytes(
        const std::vector<std::uint8_t>& bytes) {
        report_.descriptions = loadBytes(descriptions_, bytes);
        return report_.descriptions;
    }

    [[nodiscard]] const ItemLocalizationLoadReport& loadReport() const noexcept {
        return report_;
    }

    [[nodiscard]] ItemLocalizationResult lookup(
        std::int32_t itemId) const {
        ItemLocalizationResult result{};
        result.itemId = itemId;
        if (itemId < 0 || itemId >= 30) {
            result.status = ItemLocalizationLookupStatus::invalid_item_id;
            return result;
        }

        if (report_.names != ItemLocalizationTableStatus::loaded) {
            result.status = ItemLocalizationLookupStatus::name_table_not_loaded;
            return result;
        }
        result.name = names_.find(std::to_string(itemId));
        if (!result.name.has_value()) {
            result.status = ItemLocalizationLookupStatus::name_key_not_found;
            return result;
        }

        result.descriptionKey = itemId % 10;
        if (report_.descriptions != ItemLocalizationTableStatus::loaded) {
            result.status =
                ItemLocalizationLookupStatus::description_table_not_loaded;
            return result;
        }
        result.descriptionTemplate =
            descriptions_.find(std::to_string(result.descriptionKey));
        if (!result.descriptionTemplate.has_value()) {
            result.status =
                ItemLocalizationLookupStatus::description_key_not_found;
            return result;
        }

        result.descriptionHasUnresolvedNativeMacro =
            containsMacro(*result.descriptionTemplate);
        result.status = ItemLocalizationLookupStatus::resolved;
        return result;
    }

private:
    [[nodiscard]] static bool containsMacro(
        std::string_view value) noexcept {
        constexpr std::string_view macros[] = {
            "[sec]", "[rate]", "[num]", "[itemname]"
        };
        for (const std::string_view macro : macros) {
            if (value.find(macro) != std::string_view::npos) return true;
        }
        return false;
    }

    [[nodiscard]] static ItemLocalizationTableStatus loadFile(
        BinaryPlistStringTable& table,
        const std::filesystem::path& path) {
        const auto status = table.loadFile(path);
        if (status == BinaryPlistStringTableStatus::success) {
            return ItemLocalizationTableStatus::loaded;
        }
        return status == BinaryPlistStringTableStatus::io_error
            ? ItemLocalizationTableStatus::io_error
            : ItemLocalizationTableStatus::invalid_plist;
    }

    [[nodiscard]] static ItemLocalizationTableStatus loadBytes(
        BinaryPlistStringTable& table,
        const std::vector<std::uint8_t>& bytes) {
        const auto status = table.loadBytes(bytes);
        if (status == BinaryPlistStringTableStatus::success) {
            return ItemLocalizationTableStatus::loaded;
        }
        return ItemLocalizationTableStatus::invalid_plist;
    }

    BinaryPlistStringTable names_{};
    BinaryPlistStringTable descriptions_{};
    ItemLocalizationLoadReport report_{};
};

} // namespace hills_and_rivers::resources
