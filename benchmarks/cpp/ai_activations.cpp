#include <cmath>
#include <iostream>
#include <vector>

int main() {
    const int n = 512 * 1024;
    std::vector<float> x(n), r(n), s(n), si(n), g(n);
    for (int i = 0; i < n; i++) x[i] = (i % 401 - 200) * 0.02f;
    double total = 0.0;
    for (int rep = 0; rep < 10; rep++) {
        for (int i = 0; i < n; i++) r[i] = x[i] > 0.0f ? x[i] : 0.0f;
        for (int i = 0; i < n; i++) s[i] = 1.0f / (1.0f + std::exp(-x[i]));
        for (int i = 0; i < n; i++) si[i] = x[i] / (1.0f + std::exp(-x[i]));
        for (int i = 0; i < n; i++) {
            float v = x[i];
            g[i] = 0.5f * v * (1.0f + std::tanh(0.7978845608f * (v + 0.044715f * v * v * v)));
        }
        double sr = 0, ss = 0, ssi = 0, sg = 0;
        for (int i = 0; i < n; i++) { sr += r[i]; ss += s[i]; ssi += si[i]; sg += g[i]; }
        total += sr + ss + ssi + sg;
    }
    std::cout << (long long)std::floor(total / 2000.0 + 0.5) << "\n";
    return 0;
}
