n = 150_000
dist = [-1] * n
queue = [0] * n
dist[0] = 0
queue[0] = 0
head = 0
tail = 1
while head < tail:
    u = queue[head]
    head += 1
    d = dist[u] + 1
    v1 = (u * 7 + 1) % n
    if dist[v1] == -1:
        dist[v1] = d
        queue[tail] = v1
        tail += 1
    v2 = (u * 13 + 3) % n
    if dist[v2] == -1:
        dist[v2] = d
        queue[tail] = v2
        tail += 1
    v3 = (u * 29 + 5) % n
    if dist[v3] == -1:
        dist[v3] = d
        queue[tail] = v3
        tail += 1
total = sum(d for d in dist if d >= 0)
print(f"{tail} {total}")
