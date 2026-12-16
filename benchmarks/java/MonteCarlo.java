public class MonteCarlo {
    public static void main(String[] args) {
        long seed = 123456789L;
        long inside = 0;
        for (int i = 0; i < 10_000_000; i++) {
            seed = (seed * 48271L) % 2147483647L;
            double x = seed / 2147483647.0;
            seed = (seed * 48271L) % 2147483647L;
            double y = seed / 2147483647.0;
            if (x * x + y * y <= 1.0) {
                inside++;
            }
        }
        System.out.println(inside);
    }
}
