import java.nio.charset.StandardCharsets;
import java.util.zip.CRC32;

public class Crc32 {
    public static void main(String[] args) {
        String base = "novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef";
        CRC32 crc = new CRC32();
        long acc = 0;
        for (int i = 0; i < 100_000; i++) {
            crc.reset();
            crc.update((base + "-" + i).getBytes(StandardCharsets.UTF_8));
            acc = (acc + crc.getValue()) % 1_000_000_007L;
        }
        System.out.println(acc);
    }
}
