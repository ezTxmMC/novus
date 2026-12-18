public class AiActivations {
    public static void main(String[] args) {
        int n = 512 * 1024;
        float[] x = new float[n];
        float[] r = new float[n];
        float[] s = new float[n];
        float[] si = new float[n];
        float[] g = new float[n];
        for (int i = 0; i < n; i++) x[i] = (i % 401 - 200) * 0.02f;
        double total = 0.0;
        for (int rep = 0; rep < 10; rep++) {
            for (int i = 0; i < n; i++) r[i] = x[i] > 0.0f ? x[i] : 0.0f;
            for (int i = 0; i < n; i++) s[i] = (float) (1.0 / (1.0 + Math.exp(-x[i])));
            for (int i = 0; i < n; i++) si[i] = (float) (x[i] / (1.0 + Math.exp(-x[i])));
            for (int i = 0; i < n; i++) {
                double v = x[i];
                g[i] = (float) (0.5 * v * (1.0 + Math.tanh(0.7978845608 * (v + 0.044715 * v * v * v))));
            }
            double sr = 0, ss = 0, ssi = 0, sg = 0;
            for (int i = 0; i < n; i++) { sr += r[i]; ss += s[i]; ssi += si[i]; sg += g[i]; }
            total += sr + ss + ssi + sg;
        }
        System.out.println((long) Math.floor(total / 2000.0 + 0.5));
    }
}
