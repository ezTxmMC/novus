public class SsrPage {
    static void appendEscaped(StringBuilder sb, String s) {
        int len = s.length();
        for (int i = 0; i < len; i++) {
            char c = s.charAt(i);
            switch (c) {
                case '&' -> sb.append("&amp;");
                case '<' -> sb.append("&lt;");
                case '>' -> sb.append("&gt;");
                case '"' -> sb.append("&quot;");
                case '\'' -> sb.append("&#39;");
                default -> sb.append(c);
            }
        }
    }

    public static void main(String[] args) {
        StringBuilder sb = new StringBuilder(3_500_000);
        sb.append("<!doctype html><html><head><title>Dashboard</title></head><body><table><tbody>");
        int active = 0;
        for (int i = 0; i < 25_000; i++) {
            boolean isOn = (i % 3 != 0);
            String badge = isOn ? "online" : "idle";
            String cls = isOn ? "row active" : "row idle";
            if (isOn) active++;
            String name = (i % 5 == 0) ? ("Node #" + i + " <prod & \"eu\">") : ("Node #" + i + " worker");
            int score = (i * 17 + 23) % 1000;
            sb.append("<tr class=\"").append(cls).append("\" data-id=\"").append(i).append("\"><td>");
            appendEscaped(sb, name);
            sb.append("</td><td><span class=\"badge\">").append(badge).append("</span></td><td>").append(score).append("</td></tr>");
        }
        sb.append("</tbody><tfoot><tr><td colspan=\"3\">Active: ").append(active).append("</td></tr></tfoot></table></body></html>");
        System.out.println(sb.length() + " " + active);
    }
}
