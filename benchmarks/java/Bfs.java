import java.util.Arrays;

public class Bfs {
    public static void main(String[] args) {
        int n = 150_000;
        int[] dist = new int[n];
        Arrays.fill(dist, -1);
        int[] queue = new int[n];
        dist[0] = 0;
        queue[0] = 0;
        int head = 0, tail = 1;
        while (head < tail) {
            int u = queue[head++];
            int d = dist[u] + 1;
            long ul = u;
            int v1 = (int) ((ul * 7 + 1) % n);
            if (dist[v1] == -1) { dist[v1] = d; queue[tail++] = v1; }
            int v2 = (int) ((ul * 13 + 3) % n);
            if (dist[v2] == -1) { dist[v2] = d; queue[tail++] = v2; }
            int v3 = (int) ((ul * 29 + 5) % n);
            if (dist[v3] == -1) { dist[v3] = d; queue[tail++] = v3; }
        }
        long total = 0;
        for (int k = 0; k < n; k++) {
            if (dist[k] >= 0) total += dist[k];
        }
        System.out.println(tail + " " + total);
    }
}
