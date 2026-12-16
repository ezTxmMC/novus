public class Threads {
    static long worker(long start, long count) {
        long acc = 0;
        long stop = start + count;
        for (long i = start; i < stop; i++) {
            acc += (i * 31 + 7) % 997;
        }
        return acc;
    }

    public static void main(String[] args) throws Exception {
        final long chunk = 25_000_000L;
        final long[] results = new long[4];
        Thread[] threads = new Thread[4];
        for (int w = 0; w < 4; w++) {
            final int idx = w;
            threads[w] = new Thread(() -> results[idx] = worker(idx * chunk, chunk));
            threads[w].start();
        }
        long total = 0;
        for (int w = 0; w < 4; w++) {
            threads[w].join();
            total += results[w];
        }
        System.out.println(total);
    }
}
