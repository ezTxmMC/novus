#include <array>
#include <cstdint>
#include <iostream>
#include <string>

static std::array<uint32_t, 256> make_table() {
    std::array<uint32_t, 256> t{};
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) {
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
        t[i] = c;
    }
    return t;
}

static uint32_t crc32(const std::string& s, const std::array<uint32_t, 256>& table) {
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char b : s) {
        crc = table[(crc ^ b) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

int main() {
    const auto table = make_table();
    const std::string base =
        "novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef";
    uint64_t acc = 0;
    for (int i = 0; i < 100000; i++) {
        std::string msg = base + "-" + std::to_string(i);
        acc = (acc + crc32(msg, table)) % 1000000007ULL;
    }
    std::cout << acc << '\n';
}
