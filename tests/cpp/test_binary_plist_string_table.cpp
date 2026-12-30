#include "../../core/resources/binary_plist_string_table.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using namespace hills_and_rivers;

namespace {

bool expect(bool value, const char* message) {
    if (!value) std::cerr << "[FAIL] " << message << '\n';
    return value;
}

std::vector<std::uint8_t> oneStringBinaryPlist() {
    // bplist00 dictionary {"160":"Press onward"}.
    return {
        'b','p','l','i','s','t','0','0',
        0xD1, 0x01, 0x02,
        0x53, '1','6','0',
        0x5C, 'P','r','e','s','s',' ','o','n','w','a','r','d',
        0x08, 0x0B, 0x0F,
        0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x01,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x03,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x1C
    };
}

bool testBinaryPlistLoadsLocalizedStringDictionary() {
    resources::BinaryPlistStringTable table;
    const auto status = table.loadBytes(oneStringBinaryPlist());
    return expect(status == resources::BinaryPlistStringTableStatus::success,
                  "the binary plist dictionary parses successfully")
        && expect(table.size() == 1u,
                  "the top-level string dictionary contains one entry")
        && expect(table.find("160") == std::optional<std::string_view>{"Press onward"},
                  "numeric localization key resolves to its exact English value")
        && expect(!table.find("161").has_value(),
                  "unmapped resource keys remain unresolved");
}

bool testBinaryPlistRejectsInvalidHeaderAndTrailer() {
    resources::BinaryPlistStringTable table;
    auto badHeader = oneStringBinaryPlist();
    badHeader[0] = 'x';
    if (!expect(table.loadBytes(badHeader) ==
                    resources::BinaryPlistStringTableStatus::invalid_header,
                "invalid bplist header is rejected")) return false;

    auto badTrailer = oneStringBinaryPlist();
    badTrailer[badTrailer.size() - 26u] = 0;
    badTrailer[badTrailer.size() - 25u] = 0;
    return expect(table.loadBytes(badTrailer) ==
                      resources::BinaryPlistStringTableStatus::unsupported_integer_size,
                  "zero-sized offset/reference integers are rejected");
}

} // namespace

int main() {
    const bool passed =
        testBinaryPlistLoadsLocalizedStringDictionary()
        && testBinaryPlistRejectsInvalidHeaderAndTrailer();
    if (passed) {
        std::cout << "All binary plist string table tests passed\n";
    }
    return passed ? 0 : 1;
}
