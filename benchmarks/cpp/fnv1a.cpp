#include <cstdint>
#include <iostream>
#include <string>

static uint64_t fnv1a(const std::string& s) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char b : s) {
        h ^= b;
        h *= 1099511628211ULL;
    }
    return h >> 2;
}

int main() {
    uint64_t acc = 0;
    for (int i = 0; i < 500000; i++) {
        std::string key = "user:session:key:" + std::to_string(i);
        uint64_t h = fnv1a(key);
        acc = (acc + (h & 0xFFFFFFFFULL)) % 1000000007ULL;
    }
    std::cout << acc << '\n';
}
