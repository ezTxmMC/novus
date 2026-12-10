public class Html {
    static void escapeInto(StringBuilder sb, String s) {
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            switch (c) {
                case '&': sb.append("&amp;"); break;
                case '<': sb.append("&lt;"); break;
                case '>': sb.append("&gt;"); break;
                case '"': sb.append("&quot;"); break;
                case '\'': sb.append("&#39;"); break;
                default: sb.append(c); break;
            }
        }
    }

    public static void main(String[] args) {
        StringBuilder doc = new StringBuilder(50000 * 80);
        for (int i = 0; i < 50000; i++) {
            String title = (i % 4 == 0)
                ? ("Item #" + i + " <tag & \"quote\" 'single'>")
                : ("Item #" + i + " plain text");
            doc.append("<article data-id=\"").append(i).append("\"><h2>");
            escapeInto(doc, title);
            doc.append("</h2></article>");
        }
        System.out.println(doc.length());
    }
}
