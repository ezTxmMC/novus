#include <cstdint>
#include <iostream>
#include <vector>

int main() {
    const int limit = 2000000;
    std::vector<uint8_t> flags(limit + 1, 1);
    for (int p = 2; p * p <= limit; p++) {
        if (flags[p]) {
            for (int m = p * p; m <= limit; m += p) flags[m] = 0;
        }
    }
    int count = 0;
    for (int k = 2; k <= limit; k++) count += flags[k];
    std::cout << count << "\n";
    return 0;
}
