#include <cmath>
#include <iostream>
#include <vector>

int main() {
    const int rows = 512, cols = 1024;
    std::vector<float> x(rows * cols), y(rows * cols);
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++)
            x[r * cols + c] = ((r * 17 + c * 31) % 251 - 125) * 0.03f;
    double total = 0.0;
    for (int rep = 0; rep < 15; rep++) {
        double sumAll = 0.0;
        for (int r = 0; r < rows; r++) {
            const float *xr = &x[r * cols];
            float *yr = &y[r * cols];
            float mx = xr[0];
            for (int c = 1; c < cols; c++) if (xr[c] > mx) mx = xr[c];
            float s = 0.0f;
            for (int c = 0; c < cols; c++) { float e = std::exp(xr[c] - mx); yr[c] = e; s += e; }
            float inv = 1.0f / s;
            for (int c = 0; c < cols; c++) { yr[c] *= inv; sumAll += yr[c]; }
        }
        total += sumAll + y[0] * 1000.0 + y[(rows - 1) * cols + (cols - 1)] * 1000.0;
    }
    std::cout << (long long)std::floor(total + 0.5) << "\n";
    return 0;
}
