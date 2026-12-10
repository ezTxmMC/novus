import java.util.Arrays;

public class Sieve {
    public static void main(String[] args) {
        int limit = 2000000;
        byte[] flags = new byte[limit + 1];
        Arrays.fill(flags, (byte) 1);
        for (int p = 2; p * p <= limit; p++) {
            if (flags[p] == 1) {
                for (int m = p * p; m <= limit; m += p) flags[m] = 0;
            }
        }
        int count = 0;
        for (int k = 2; k <= limit; k++) count += flags[k];
        System.out.println(count);
    }
}
