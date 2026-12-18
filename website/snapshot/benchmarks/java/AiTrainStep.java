import java.util.Arrays;

public class AiTrainStep {
    static void matmul(float[] a, float[] b, float[] c, int m, int n, int k) {
        Arrays.fill(c, 0.0f);
        for (int i = 0; i < m; i++)
            for (int kk = 0; kk < k; kk++) {
                float av = a[i * k + kk];
                for (int j = 0; j < n; j++) c[i * n + j] += av * b[kk * n + j];
            }
    }

    static void transpose(float[] a, float[] out, int r, int c) {
        for (int i = 0; i < r; i++)
            for (int j = 0; j < c; j++) out[j * r + i] = a[i * c + j];
    }

    static void adamw(float[] p, float[] g, float[] m, float[] v, int step) {
        float lr = 0.05f, b1 = 0.9f, b2 = 0.999f, eps = 1e-8f, wd = 0.01f;
        float bc1 = (float) (1.0 - Math.pow(b1, step));
        float bc2 = (float) (1.0 - Math.pow(b2, step));
        for (int i = 0; i < p.length; i++) {
            float gi = g[i];
            m[i] = b1 * m[i] + (1.0f - b1) * gi;
            v[i] = b2 * v[i] + (1.0f - b2) * gi * gi;
            p[i] = p[i] * (1.0f - lr * wd) - lr * (m[i] / bc1) / ((float) Math.sqrt(v[i] / bc2) + eps);
        }
    }

    public static void main(String[] args) {
        int B = 64, D = 128, H = 256, C = 32;
        float[] x = new float[B * D], xT = new float[D * B];
        float[] w1 = new float[D * H], w2 = new float[H * C], w2T = new float[C * H];
        float[] m1 = new float[D * H], v1 = new float[D * H], m2 = new float[H * C], v2 = new float[H * C];
        float[] hPre = new float[B * H], h = new float[B * H], hT = new float[H * B];
        float[] logits = new float[B * C], dLogits = new float[B * C];
        float[] dW2 = new float[H * C], dH = new float[B * H], dHPre = new float[B * H], dW1 = new float[D * H];
        int[] targets = new int[B];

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
        float invB = 1.0f / (float) B;
        for (int step = 1; step <= 20; step++) {
            matmul(x, w1, hPre, B, H, D);
            for (int i = 0; i < B * H; i++) h[i] = (float) (hPre[i] / (1.0 + Math.exp(-hPre[i])));
            matmul(h, w2, logits, B, C, H);
            double loss = 0.0;
            for (int r = 0; r < B; r++) {
                int off = r * C;
                float mx = logits[off];
                for (int c = 1; c < C; c++) if (logits[off + c] > mx) mx = logits[off + c];
                float s = 0.0f;
                for (int c = 0; c < C; c++) { float e = (float) Math.exp(logits[off + c] - mx); dLogits[off + c] = e; s += e; }
                float inv = 1.0f / s;
                for (int c = 0; c < C; c++) dLogits[off + c] *= inv;
                float pt = Math.max(dLogits[off + targets[r]], 1e-12f);
                loss -= Math.log(pt);
                for (int c = 0; c < C; c++) dLogits[off + c] *= invB;
                dLogits[off + targets[r]] -= invB;
            }
            loss /= (double) B;
            if (step == 1) firstLoss = loss;
            lastLoss = loss;

            transpose(h, hT, B, H);
            matmul(hT, dLogits, dW2, H, C, B);
            transpose(w2, w2T, H, C);
            matmul(dLogits, w2T, dH, B, H, C);
            for (int i = 0; i < B * H; i++) {
                double xv = hPre[i], sig = 1.0 / (1.0 + Math.exp(-xv));
                dHPre[i] = (float) (dH[i] * sig * (1.0 + xv * (1.0 - sig)));
            }
            matmul(xT, dHPre, dW1, D, H, B);
            adamw(w1, dW1, m1, v1, step);
            adamw(w2, dW2, m2, v2, step);
        }
        System.out.println((long) Math.floor(firstLoss * 100.0 + 0.5) + " " + (long) Math.floor(lastLoss * 100.0 + 0.5));
    }
}
