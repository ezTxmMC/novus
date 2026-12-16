#include <cstdint>
#include <iostream>
#include <thread>

static int64_t worker(int64_t start, int64_t count) {
    int64_t acc = 0;
    int64_t stop = start + count;
    for (int64_t i = start; i < stop; i++) {
        acc += (i * 31 + 7) % 997;
    }
    return acc;
}

int main() {
    constexpr int64_t chunk = 25000000;
    int64_t r0 = 0, r1 = 0, r2 = 0, r3 = 0;
    std::thread t0([&] { r0 = worker(0, chunk); });
    std::thread t1([&] { r1 = worker(chunk, chunk); });
    std::thread t2([&] { r2 = worker(chunk * 2, chunk); });
    std::thread t3([&] { r3 = worker(chunk * 3, chunk); });
    t0.join();
    t1.join();
    t2.join();
    t3.join();
    std::cout << (r0 + r1 + r2 + r3) << '\n';
}
