#include <cmath>
#include <iostream>
#include <vector>

static void matmul(const std::vector<float> &a, const std::vector<float> &b, std::vector<float> &c, int m, int n, int k) {
    std::fill(c.begin(), c.end(), 0.0f);
    for (int i = 0; i < m; i++)
        for (int kk = 0; kk < k; kk++) {
            float av = a[i * k + kk];
            for (int j = 0; j < n; j++) c[i * n + j] += av * b[kk * n + j];
        }
}

static void transpose(const std::vector<float> &a, std::vector<float> &out, int r, int c) {
    for (int i = 0; i < r; i++)
        for (int j = 0; j < c; j++) out[j * r + i] = a[i * c + j];
}

static void adamw(std::vector<float> &p, const std::vector<float> &g, std::vector<float> &m, std::vector<float> &v, int step) {
    float lr = 0.05f, b1 = 0.9f, b2 = 0.999f, eps = 1e-8f, wd = 0.01f;
    float bc1 = 1.0f - std::pow(b1, (float)step), bc2 = 1.0f - std::pow(b2, (float)step);
    for (size_t i = 0; i < p.size(); i++) {
        float gi = g[i];
        m[i] = b1 * m[i] + (1.0f - b1) * gi;
        v[i] = b2 * v[i] + (1.0f - b2) * gi * gi;
        p[i] = p[i] * (1.0f - lr * wd) - lr * (m[i] / bc1) / (std::sqrt(v[i] / bc2) + eps);
    }
}

int main() {
    const int B = 64, D = 128, H = 256, C = 32;
    std::vector<float> x(B * D), xT(D * B), w1(D * H), w2(H * C), w2T(C * H);
    std::vector<float> m1(D * H, 0), v1(D * H, 0), m2(H * C, 0), v2(H * C, 0);
    std::vector<float> hPre(B * H), h(B * H), hT(H * B), logits(B * C), dLogits(B * C);
    std::vector<float> dW2(H * C), dH(B * H), dHPre(B * H), dW1(D * H);
    std::vector<int> targets(B);
    for (int i = 0; i < B; i++) {
        targets[i] = (i * 5 + 3) % C;
        for (int j = 0; j < D; j++) x[i * D + j] = ((i * 19 + j * 7) % 97 - 48) * 0.02f;
    }
    for (int i = 0; i < D; i++)
        for (int j = 0; j < H; j++) w1[i * H + j] = ((i * 11 + j * 23) % 89 - 44) * 0.015f;
    for (int i = 0; i < H; i++)
        for (int j = 0; j < C; j++) w2[i * C + j] = ((i * 29 + j * 13) % 83 - 41) * 0.015f;
    transpose(x, xT, B, D);

    double firstLoss = 0.0, lastLoss = 0.0;
    for (int step = 1; step <= 20; step++) {
        matmul(x, w1, hPre, B, H, D);
        for (int i = 0; i < B * H; i++) h[i] = hPre[i] / (1.0f + std::exp(-hPre[i]));
        matmul(h, w2, logits, B, C, H);
        double loss = 0.0;
        float invB = 1.0f / (float)B;
        for (int r = 0; r < B; r++) {
            float *lr = &logits[r * C], *gr = &dLogits[r * C];
            float mx = lr[0];
            for (int c = 1; c < C; c++) if (lr[c] > mx) mx = lr[c];
            float s = 0.0f;
            for (int c = 0; c < C; c++) { gr[c] = std::exp(lr[c] - mx); s += gr[c]; }
            float inv = 1.0f / s;
            for (int c = 0; c < C; c++) gr[c] *= inv;
            float pt = gr[targets[r]];
            loss -= std::log(pt > 1e-12f ? pt : 1e-12f);
            for (int c = 0; c < C; c++) gr[c] *= invB;
            gr[targets[r]] -= invB;
        }
        loss /= (double)B;
        if (step == 1) firstLoss = loss;
        lastLoss = loss;

        transpose(h, hT, B, H);
        matmul(hT, dLogits, dW2, H, C, B);
        transpose(w2, w2T, H, C);
        matmul(dLogits, w2T, dH, B, H, C);
        for (int i = 0; i < B * H; i++) {
            float xv = hPre[i], sig = 1.0f / (1.0f + std::exp(-xv));
            dHPre[i] = dH[i] * sig * (1.0f + xv * (1.0f - sig));
        }
        matmul(xT, dHPre, dW1, D, H, B);
        adamw(w1, dW1, m1, v1, step);
        adamw(w2, dW2, m2, v2, step);
    }
    std::cout << (long long)std::floor(firstLoss * 100.0 + 0.5) << " "
              << (long long)std::floor(lastLoss * 100.0 + 0.5) << "\n";
    return 0;
}
