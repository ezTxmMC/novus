#include <cmath>
#include <iostream>
#include <vector>

int main() {
    const int n = 512;
    std::vector<float> a(n * n), b(n * n), c(n * n, 0.0f);
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            a[i * n + j] = ((i * 7 + j * 13) % 97 - 48) * 0.01f;
            b[i * n + j] = ((i * 11 + j * 3) % 89 - 44) * 0.01f;
        }
    }
    for (int i = 0; i < n; i++) {
        const float *ar = &a[i * n];
        float *cr = &c[i * n];
        for (int k = 0; k < n; k++) {
            float av = ar[k];
            const float *br = &b[k * n];
            for (int j = 0; j < n; j++) {
                cr[j] += av * br[j];
            }
        }
    }
    double sum = 0.0;
    for (float v : c) sum += v;
    std::cout << (long long)std::floor(sum + 0.5) << "\n";
    return 0;
}
