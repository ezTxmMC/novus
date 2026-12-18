#include <cmath>
#include <iostream>
#include <vector>

int main() {
    const int rows = 512, cols = 1024;
    std::vector<float> x(rows * cols), w(cols), y(rows * cols);
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++)
            x[r * cols + c] = ((r * 13 + c * 7) % 199 - 99) * 0.02f;
    for (int c = 0; c < cols; c++) w[c] = 0.5f + (c % 50) * 0.02f;
    double total = 0.0;
    for (int rep = 0; rep < 20; rep++) {
        double s = 0.0;
        for (int r = 0; r < rows; r++) {
            const float *xr = &x[r * cols];
            float *yr = &y[r * cols];
            float ss = 0.0f;
            for (int c = 0; c < cols; c++) ss += xr[c] * xr[c];
            float inv = 1.0f / std::sqrt(ss / (float)cols + 1e-5f);
            for (int c = 0; c < cols; c++) { yr[c] = xr[c] * inv * w[c]; s += yr[c]; }
        }
        total += s;
    }
    std::cout << (long long)std::floor(total / 100.0 + 0.5) << "\n";
    return 0;
}
