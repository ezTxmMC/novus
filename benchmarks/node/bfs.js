const n = 150000;
const dist = new Int32Array(n).fill(-1);
const queue = new Int32Array(n);
dist[0] = 0;
queue[0] = 0;
let head = 0;
let tail = 1;
while (head < tail) {
    const u = queue[head++];
    const d = dist[u] + 1;
    const v1 = (u * 7 + 1) % n;
    if (dist[v1] === -1) { dist[v1] = d; queue[tail++] = v1; }
    const v2 = (u * 13 + 3) % n;
    if (dist[v2] === -1) { dist[v2] = d; queue[tail++] = v2; }
    const v3 = (u * 29 + 5) % n;
    if (dist[v3] === -1) { dist[v3] = d; queue[tail++] = v3; }
}
let total = 0;
for (let k = 0; k < n; k++) {
    if (dist[k] >= 0) total += dist[k];
}
console.log(`${tail} ${total}`);
