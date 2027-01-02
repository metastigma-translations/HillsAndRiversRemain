#pragma once

// Minimal binary-plist reader for the flat string dictionaries used by
// Apple .strings resources. It intentionally supports only plist dictionaries
// whose keys and values are strings; unsupported object types are skipped.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hills_and_rivers::resources {

enum class BinaryPlistStringTableStatus {
    success,
    io_error,
    invalid_header,
    invalid_trailer,
    unsupported_integer_size,
    invalid_offset_table,
    invalid_root_object,
    malformed_dictionary,
    malformed_string
};

class BinaryPlistStringTable {
public:
    [[nodiscard]] BinaryPlistStringTableStatus loadFile(
        const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input) return BinaryPlistStringTableStatus::io_error;
        std::vector<std::uint8_t> bytes;
        for (char byte = 0; input.get(byte);) {
            bytes.push_back(static_cast<std::uint8_t>(
                static_cast<unsigned char>(byte)));
        }
        if (input.bad()) return BinaryPlistStringTableStatus::io_error;
        return loadBytes(bytes);
    }

    [[nodiscard]] BinaryPlistStringTableStatus loadBytes(
        const std::vector<std::uint8_t>& bytes) {
        entries_.clear();
        bytes_ = bytes;
        offsets_.clear();

        if (bytes_.size() < 40u ||
            bytes_[0] != 'b' || bytes_[1] != 'p' ||
            bytes_[2] != 'l' || bytes_[3] != 'i' ||
            bytes_[4] != 's' || bytes_[5] != 't' ||
            bytes_[6] != '0' || bytes_[7] != '0') {
            return BinaryPlistStringTableStatus::invalid_header;
        }

        const std::size_t trailer = bytes_.size() - 32u;
        offsetIntegerSize_ = bytes_[trailer + 6u];
        objectReferenceSize_ = bytes_[trailer + 7u];
        if (!validIntegerSize(offsetIntegerSize_) ||
            !validIntegerSize(objectReferenceSize_)) {
            return BinaryPlistStringTableStatus::unsupported_integer_size;
        }

        const auto objectCount = readUnsigned(trailer + 8u, 8u);
        const auto topObject = readUnsigned(trailer + 16u, 8u);
        const auto offsetTable = readUnsigned(trailer + 24u, 8u);
        if (!objectCount.has_value() || !topObject.has_value() ||
            !offsetTable.has_value() ||
            *objectCount == 0u ||
            *objectCount > static_cast<std::uint64_t>(bytes_.size()) ||
            *topObject >= *objectCount ||
            *offsetTable >= trailer) {
            return BinaryPlistStringTableStatus::invalid_trailer;
        }

        objectCount_ = static_cast<std::size_t>(*objectCount);
        offsets_.reserve(objectCount_);
        const std::size_t tableStart = static_cast<std::size_t>(*offsetTable);
        for (std::size_t index = 0; index < objectCount_; ++index) {
            const std::size_t byteOffset =
                tableStart + index * static_cast<std::size_t>(offsetIntegerSize_);
            const auto offset = readUnsigned(
                byteOffset, static_cast<std::size_t>(offsetIntegerSize_));
            if (!offset.has_value() || *offset >= *offsetTable ||
                *offset >= bytes_.size()) {
                offsets_.clear();
                return BinaryPlistStringTableStatus::invalid_offset_table;
            }
            offsets_.push_back(static_cast<std::size_t>(*offset));
        }

        const auto parsed = parseRootDictionary(
            static_cast<std::size_t>(*topObject));
        return parsed
            ? BinaryPlistStringTableStatus::success
            : BinaryPlistStringTableStatus::malformed_dictionary;
    }

    [[nodiscard]] std::optional<std::string_view> find(
        std::string_view key) const noexcept {
        const auto found = entries_.find(std::string(key));
        if (found == entries_.end()) return std::nullopt;
        return std::string_view(found->second);
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return entries_.size();
    }

    [[nodiscard]] bool empty() const noexcept {
        return entries_.empty();
    }

private:
    struct StringObject {
        bool valid{false};
        std::string value{};
        std::size_t nextOffset{0};
    };

    [[nodiscard]] static constexpr bool validIntegerSize(
        std::uint8_t size) noexcept {
        return size == 1u || size == 2u || size == 4u || size == 8u;
    }

    [[nodiscard]] std::optional<std::uint64_t> readUnsigned(
        std::size_t offset,
        std::size_t size) const noexcept {
        if (size == 0u || size > 8u ||
            offset > bytes_.size() ||
            size > bytes_.size() - offset) {
            return std::nullopt;
        }
        std::uint64_t value = 0;
        for (std::size_t index = 0; index < size; ++index) {
            value = (value << 8u) | bytes_[offset + index];
        }
        return value;
    }

    [[nodiscard]] std::optional<std::size_t> readObjectLength(
        std::uint8_t info,
        std::size_t& cursor) const noexcept {
        if (info < 0x0Fu) return static_cast<std::size_t>(info);
        if (cursor >= bytes_.size()) return std::nullopt;

        const std::uint8_t marker = bytes_[cursor++];
        if ((marker >> 4u) != 0x01u) return std::nullopt;
        const std::uint8_t integerInfo = marker & 0x0Fu;
        if (integerInfo > 3u) return std::nullopt;
        const std::size_t integerSize =
            static_cast<std::size_t>(1u) << integerInfo;
        const auto length = readUnsigned(cursor, integerSize);
        if (!length.has_value() ||
            *length > static_cast<std::uint64_t>(
                std::numeric_limits<std::size_t>::max())) {
            return std::nullopt;
        }
        cursor += integerSize;
        return static_cast<std::size_t>(*length);
    }

    static void appendUtf8(std::string& output, std::uint32_t codePoint) {
        if (codePoint <= 0x7Fu) {
            output.push_back(static_cast<char>(codePoint));
        } else if (codePoint <= 0x7FFu) {
            output.push_back(static_cast<char>(0xC0u | (codePoint >> 6u)));
            output.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
        } else if (codePoint <= 0xFFFFu) {
            output.push_back(static_cast<char>(0xE0u | (codePoint >> 12u)));
            output.push_back(static_cast<char>(0x80u | ((codePoint >> 6u) & 0x3Fu)));
            output.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
        } else {
            output.push_back(static_cast<char>(0xF0u | (codePoint >> 18u)));
            output.push_back(static_cast<char>(0x80u | ((codePoint >> 12u) & 0x3Fu)));
            output.push_back(static_cast<char>(0x80u | ((codePoint >> 6u) & 0x3Fu)));
            output.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
        }
    }

    [[nodiscard]] StringObject readStringObject(
        std::size_t objectReference) const {
        StringObject result{};
        if (objectReference >= offsets_.size()) return result;
        std::size_t cursor = offsets_[objectReference];
        if (cursor >= bytes_.size()) return result;

        const std::uint8_t marker = bytes_[cursor++];
        const std::uint8_t type = marker >> 4u;
        const std::uint8_t info = marker & 0x0Fu;
        if (type != 0x05u && type != 0x06u && type != 0x07u) {
            return result;
        }

        const auto length = readObjectLength(info, cursor);
        if (!length.has_value()) return result;
        const std::size_t unitSize = type == 0x06u ? 2u : 1u;
        if (*length > (bytes_.size() - cursor) / unitSize) return result;
        const std::size_t byteLength = *length * unitSize;
        const std::size_t end = cursor + byteLength;

        if (type == 0x05u || type == 0x07u) {
            result.value.assign(
                reinterpret_cast<const char*>(bytes_.data() + cursor),
                byteLength);
        } else {
            result.value.reserve(*length);
            for (std::size_t index = 0; index < *length; ++index) {
                const std::uint32_t first =
                    (static_cast<std::uint32_t>(bytes_[cursor + index * 2u]) << 8u) |
                    bytes_[cursor + index * 2u + 1u];
                std::uint32_t codePoint = first;
                if (first >= 0xD800u && first <= 0xDBFFu &&
                    index + 1u < *length) {
                    const std::size_t nextIndex = index + 1u;
                    const std::uint32_t second =
                        (static_cast<std::uint32_t>(
                            bytes_[cursor + nextIndex * 2u]) << 8u) |
                        bytes_[cursor + nextIndex * 2u + 1u];
                    if (second >= 0xDC00u && second <= 0xDFFFu) {
                        codePoint = 0x10000u +
                            ((first - 0xD800u) << 10u) +
                            (second - 0xDC00u);
                        ++index;
                    } else {
                        codePoint = 0xFFFDu;
                    }
                } else if (first >= 0xD800u && first <= 0xDFFFu) {
                    codePoint = 0xFFFDu;
                }
                appendUtf8(result.value, codePoint);
            }
        }

        result.valid = true;
        result.nextOffset = end;
        return result;
    }

    [[nodiscard]] std::optional<std::size_t> readObjectReference(
        std::size_t& cursor) const noexcept {
        const auto value = readUnsigned(
            cursor, static_cast<std::size_t>(objectReferenceSize_));
        if (!value.has_value() || *value >= objectCount_) return std::nullopt;
        cursor += static_cast<std::size_t>(objectReferenceSize_);
        return static_cast<std::size_t>(*value);
    }

    [[nodiscard]] bool parseRootDictionary(std::size_t topObject) {
        if (topObject >= offsets_.size()) return false;
        std::size_t cursor = offsets_[topObject];
        if (cursor >= bytes_.size()) return false;

        const std::uint8_t marker = bytes_[cursor++];
        if ((marker >> 4u) != 0x0Du) return false;
        const auto count = readObjectLength(marker & 0x0Fu, cursor);
        if (!count.has_value() ||
            *count > (bytes_.size() - cursor) /
                (2u * static_cast<std::size_t>(objectReferenceSize_))) {
            return false;
        }

        std::vector<std::size_t> keyReferences;
        std::vector<std::size_t> valueReferences;
        keyReferences.reserve(*count);
        valueReferences.reserve(*count);

        for (std::size_t index = 0; index < *count; ++index) {
            const auto reference = readObjectReference(cursor);
            if (!reference.has_value()) return false;
            keyReferences.push_back(*reference);
        }
        for (std::size_t index = 0; index < *count; ++index) {
            const auto reference = readObjectReference(cursor);
            if (!reference.has_value()) return false;
            valueReferences.push_back(*reference);
        }

        for (std::size_t index = 0; index < *count; ++index) {
            StringObject key = readStringObject(keyReferences[index]);
            if (!key.valid) continue;
            StringObject value = readStringObject(valueReferences[index]);
            if (!value.valid) continue;
            entries_[std::move(key.value)] = std::move(value.value);
        }
        return true;
    }

    std::vector<std::uint8_t> bytes_{};
    std::vector<std::size_t> offsets_{};
    std::unordered_map<std::string, std::string> entries_{};
    std::size_t objectCount_{0};
    std::uint8_t offsetIntegerSize_{0};
    std::uint8_t objectReferenceSize_{0};
};

} // namespace hills_and_rivers::resources
