#include <cstdint>
#include <iostream>
#include <vector>

int main() {
    constexpr int n = 150000;
    std::vector<int> dist(n, -1);
    std::vector<int> queue(n, 0);
    dist[0] = 0;
    queue[0] = 0;
    int head = 0, tail = 1;
    while (head < tail) {
        int u = queue[head++];
        int d = dist[u] + 1;
        int64_t ul = u;
        int v1 = static_cast<int>((ul * 7 + 1) % n);
        if (dist[v1] == -1) { dist[v1] = d; queue[tail++] = v1; }
        int v2 = static_cast<int>((ul * 13 + 3) % n);
        if (dist[v2] == -1) { dist[v2] = d; queue[tail++] = v2; }
        int v3 = static_cast<int>((ul * 29 + 5) % n);
        if (dist[v3] == -1) { dist[v3] = d; queue[tail++] = v3; }
    }
    int64_t total = 0;
    for (int k = 0; k < n; k++) {
        if (dist[k] >= 0) total += dist[k];
    }
    std::cout << tail << ' ' << total << '\n';
}
