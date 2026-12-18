public class AiMatAdd {
    public static void main(String[] args) {
        int n = 512 * 1024;
        float[] a = new float[n];
        float[] b = new float[n];
        float[] c = new float[n];
        for (int i = 0; i < n; i++) {
            a[i] = ((i * 3) % 101 - 50) * 0.01f;
            b[i] = ((i * 7) % 97 - 48) * 0.01f;
            c[i] = ((i * 11) % 89 - 44) * 0.01f;
        }
        for (int rep = 0; rep < 40; rep++) {
            for (int i = 0; i < n; i++) a[i] += b[i];
            for (int i = 0; i < n; i++) a[i] *= 0.95f;
            for (int i = 0; i < n; i++) a[i] += 0.25f * c[i];
        }
        double sum = 0.0;
        for (float v : a) sum += v;
        System.out.println((long) Math.floor(sum / 10.0 + 0.5));
    }
}
