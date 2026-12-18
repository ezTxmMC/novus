public class AiMatMul {
    public static void main(String[] args) {
        int n = 512;
        float[] a = new float[n * n];
        float[] b = new float[n * n];
        float[] c = new float[n * n];
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                a[i * n + j] = ((i * 7 + j * 13) % 97 - 48) * 0.01f;
                b[i * n + j] = ((i * 11 + j * 3) % 89 - 44) * 0.01f;
            }
        }
        for (int i = 0; i < n; i++) {
            int row = i * n;
            for (int k = 0; k < n; k++) {
                float av = a[row + k];
                int brow = k * n;
                for (int j = 0; j < n; j++) {
                    c[row + j] += av * b[brow + j];
                }
            }
        }
        double sum = 0.0;
        for (float v : c) sum += v;
        System.out.println((long) Math.floor(sum + 0.5));
    }
}
