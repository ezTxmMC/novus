import java.nio.charset.StandardCharsets;

public class Fnv1a {
    static long fnv1a(byte[] data) {
        long h = 0xcbf29ce484222325L;
        for (byte b : data) {
            h ^= (b & 0xFFL);
            h *= 0x100000001b3L;
        }
        return h >>> 2;
    }

    public static void main(String[] args) {
        long acc = 0;
        for (int i = 0; i < 500_000; i++) {
            long h = fnv1a(("user:session:key:" + i).getBytes(StandardCharsets.UTF_8));
            acc = (acc + (h & 0xFFFFFFFFL)) % 1_000_000_007L;
        }
        System.out.println(acc);
    }
}
