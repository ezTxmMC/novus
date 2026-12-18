public class AiSoftmax {
    public static void main(String[] args) {
        int rows = 512, cols = 1024;
        float[] x = new float[rows * cols];
        float[] y = new float[rows * cols];
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++)
                x[r * cols + c] = ((r * 17 + c * 31) % 251 - 125) * 0.03f;
        double total = 0.0;
        for (int rep = 0; rep < 15; rep++) {
            double sumAll = 0.0;
            for (int r = 0; r < rows; r++) {
                int off = r * cols;
                float mx = x[off];
                for (int c = 1; c < cols; c++) if (x[off + c] > mx) mx = x[off + c];
                float s = 0.0f;
                for (int c = 0; c < cols; c++) { float e = (float) Math.exp(x[off + c] - mx); y[off + c] = e; s += e; }
                float inv = 1.0f / s;
                for (int c = 0; c < cols; c++) { y[off + c] *= inv; sumAll += y[off + c]; }
            }
            total += sumAll + y[0] * 1000.0 + y[(rows - 1) * cols + (cols - 1)] * 1000.0;
        }
        System.out.println((long) Math.floor(total + 0.5));
    }
}
