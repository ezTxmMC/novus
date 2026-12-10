import java.util.ArrayList;

public class JsonB {
    static class Record {
        int id;
        String name;
        int score;
        boolean active;
        Record(int id, String name, int score, boolean active) {
            this.id = id; this.name = name; this.score = score; this.active = active;
        }
    }

    static String serialize(ArrayList<Record> items) {
        StringBuilder sb = new StringBuilder(items.size() * 64);
        sb.append('[');
        for (int i = 0; i < items.size(); i++) {
            if (i > 0) sb.append(',');
            Record r = items.get(i);
            sb.append("{\"id\":").append(r.id)
              .append(",\"name\":\"").append(r.name)
              .append("\",\"score\":").append(r.score)
              .append(",\"active\":").append(r.active).append('}');
        }
        sb.append(']');
        return sb.toString();
    }

    static class Parser {
        final String s;
        int i = 0;
        Parser(String s) { this.s = s; }
        void ws() { while (i < s.length() && Character.isWhitespace(s.charAt(i))) i++; }
        String str() {
            ws(); i++;
            int start = i;
            while (s.charAt(i) != '"') i++;
            String r = s.substring(start, i);
            i++;
            return r;
        }
        int num() {
            ws();
            int v = 0;
            while (i < s.length() && s.charAt(i) >= '0' && s.charAt(i) <= '9') {
                v = v * 10 + (s.charAt(i) - '0'); i++;
            }
            return v;
        }
        boolean bool() {
            ws();
            if (s.charAt(i) == 't') { i += 4; return true; }
            i += 5; return false;
        }
        ArrayList<Record> parse() {
            ArrayList<Record> out = new ArrayList<>(20000);
            ws(); i++;
            while (true) {
                ws();
                if (s.charAt(i) == ']') { i++; break; }
                int id = 0, score = 0; String name = ""; boolean active = false;
                i++;
                while (true) {
                    String k = str();
                    ws(); i++;
                    if (k.equals("id")) id = num();
                    else if (k.equals("name")) name = str();
                    else if (k.equals("score")) score = num();
                    else if (k.equals("active")) active = bool();
                    ws();
                    if (s.charAt(i) == ',') { i++; continue; }
                    i++; break;
                }
                out.add(new Record(id, name, score, active));
                ws();
                if (s.charAt(i) == ',') i++;
            }
            return out;
        }
    }

    public static void main(String[] args) {
        ArrayList<Record> items = new ArrayList<>(20000);
        for (int i = 0; i < 20000; i++) {
            items.add(new Record(i, "user_" + (i % 100), (i * 17) % 1000, i % 2 == 0));
        }
        String text = serialize(items);
        ArrayList<Record> parsed = new Parser(text).parse();
        long sum = 0;
        for (Record r : parsed) {
            if (r.active) sum += r.score;
        }
        System.out.println(parsed.size() + " " + sum);
    }
}
