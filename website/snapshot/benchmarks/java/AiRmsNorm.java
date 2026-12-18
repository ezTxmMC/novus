public class AiRmsNorm {
    public static void main(String[] args) {
        int rows = 512, cols = 1024;
        float[] x = new float[rows * cols];
        float[] w = new float[cols];
        float[] y = new float[rows * cols];
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++)
                x[r * cols + c] = ((r * 13 + c * 7) % 199 - 99) * 0.02f;
        for (int c = 0; c < cols; c++) w[c] = 0.5f + (c % 50) * 0.02f;
        double total = 0.0;
        for (int rep = 0; rep < 20; rep++) {
            double s = 0.0;
            for (int r = 0; r < rows; r++) {
                int off = r * cols;
                float ss = 0.0f;
                for (int c = 0; c < cols; c++) ss += x[off + c] * x[off + c];
                float inv = (float) (1.0 / Math.sqrt(ss / (double) cols + 1e-5));
                for (int c = 0; c < cols; c++) { y[off + c] = x[off + c] * inv * w[c]; s += y[off + c]; }
            }
            total += s;
        }
        System.out.println((long) Math.floor(total / 100.0 + 0.5));
    }
}
