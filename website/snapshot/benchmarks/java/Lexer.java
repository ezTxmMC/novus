import java.nio.charset.StandardCharsets;

public class Lexer {
    public static void main(String[] args) {
        String block = "let value_0 = (alpha + 12345) * 67 - \"hello world\";\n" +
            "if (count >= 42 && ready != false) { total = total + 1; }\n" +
            "return compute(item_9, \"text_literal\", 98765);\n" +
            "// comment line with words 12345\n";
        String src = block.repeat(25_000);
        byte[] b = src.getBytes(StandardCharsets.UTF_8);
        int n = b.length;
        int i = 0;
        long ids = 0, nums = 0, strs = 0, ops = 0;
        while (i < n) {
            int c = b[i] & 0xFF;
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                i++;
            } else if (c == '/' && i + 1 < n && b[i + 1] == '/') {
                i += 2;
                while (i < n && b[i] != '\n') i++;
            } else if (c == '"') {
                i++;
                while (i < n && b[i] != '"') i++;
                if (i < n) i++;
                strs++;
            } else if (c >= '0' && c <= '9') {
                i++;
                while (i < n && b[i] >= '0' && b[i] <= '9') i++;
                nums++;
            } else if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_') {
                i++;
                while (i < n) {
                    int d = b[i] & 0xFF;
                    if ((d >= 'A' && d <= 'Z') || (d >= 'a' && d <= 'z') || (d >= '0' && d <= '9') || d == '_') i++;
                    else break;
                }
                ids++;
            } else {
                ops++;
                i++;
            }
        }
        System.out.println(ids + " " + nums + " " + strs + " " + ops);
    }
}
