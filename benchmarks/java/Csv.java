import java.util.HashMap;

public class Csv {
    public static void main(String[] args) {
        StringBuilder sb = new StringBuilder(100000 * 16);
        for (int i = 0; i < 100000; i++) {
            if (i > 0) sb.append('\n');
            sb.append("dept_").append(i % 20).append(',').append((i * 37) % 500).append(',').append(i % 5);
        }
        String doc = sb.toString();
        HashMap<String, Long> totals = new HashMap<>();
        long grand = 0;
        for (String line : doc.split("\n")) {
            String[] cols = line.split(",");
            long val = Long.parseLong(cols[1]) * (Long.parseLong(cols[2]) + 1);
            totals.merge(cols[0], val, Long::sum);
            grand += val;
        }
        System.out.println(totals.size() + " " + totals.get("dept_0") + " " + grand);
    }
}
