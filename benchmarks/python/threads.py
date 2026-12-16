import threading

def worker(start, count, out, idx):
    acc = 0
    for i in range(start, start + count):
        acc += (i * 31 + 7) % 997
    out[idx] = acc

chunk = 25_000_000
results = [0, 0, 0, 0]
threads = []
for w in range(4):
    t = threading.Thread(target=worker, args=(w * chunk, chunk, results, w))
    t.start()
    threads.append(t)
for t in threads:
    t.join()
print(sum(results))
