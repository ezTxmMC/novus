#include <cstdint>
#include <iostream>

int main() {
    int64_t seed = 123456789;
    int64_t inside = 0;
    for (int i = 0; i < 10000000; i++) {
        seed = (seed * 48271) % 2147483647;
        double x = seed / 2147483647.0;
        seed = (seed * 48271) % 2147483647;
        double y = seed / 2147483647.0;
        if (x * x + y * y <= 1.0) {
            inside++;
        }
    }
    std::cout << inside << '\n';
}
