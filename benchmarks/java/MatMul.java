public class MatMul {
    public static void main(String[] args) {
        int n = 200;
        double[] a = new double[n * n];
        double[] b = new double[n * n];
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                a[i * n + j] = ((i * 3 + j * 7) % 100) / 100.0;
                b[i * n + j] = ((i * 5 + j * 11) % 100) / 100.0;
            }
        }
        double total = 0.0;
        for (int i = 0; i < n; i++) {
            int row = i * n;
            for (int j = 0; j < n; j++) {
                double sum = 0.0;
                for (int k = 0; k < n; k++) sum += a[row + k] * b[k * n + j];
                total += sum;
            }
        }
        System.out.println(Math.round(total));
    }
}
