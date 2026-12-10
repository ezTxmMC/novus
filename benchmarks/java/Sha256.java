import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;

public class Sha256 {
    static final char[] HEX = "0123456789abcdef".toCharArray();

    public static void main(String[] args) throws Exception {
        MessageDigest md = MessageDigest.getInstance("SHA-256");
        int zeros = 0;
        byte[] last = null;
        for (int i = 0; i < 50000; i++) {
            last = md.digest(("novus-bench-message-" + i).getBytes(StandardCharsets.UTF_8));
            if ((last[0] & 0xf0) == 0) zeros++;
        }
        StringBuilder sb = new StringBuilder(16);
        for (int i = 0; i < 8; i++) {
            sb.append(HEX[(last[i] >> 4) & 0xf]).append(HEX[last[i] & 0xf]);
        }
        System.out.println(zeros + " " + sb);
    }
}
