fn main() {
    let n: usize = 150_000;
    let mut dist = vec![-1i32; n];
    let mut queue = vec![0usize; n];
    dist[0] = 0;
    queue[0] = 0;
    let mut head: usize = 0;
    let mut tail: usize = 1;
    while head < tail {
        let u = queue[head];
        head += 1;
        let d = dist[u] + 1;
        let v1 = (u * 7 + 1) % n;
        if dist[v1] == -1 { dist[v1] = d; queue[tail] = v1; tail += 1; }
        let v2 = (u * 13 + 3) % n;
        if dist[v2] == -1 { dist[v2] = d; queue[tail] = v2; tail += 1; }
        let v3 = (u * 29 + 5) % n;
        if dist[v3] == -1 { dist[v3] = d; queue[tail] = v3; tail += 1; }
    }
    let mut total: i64 = 0;
    for &d in &dist {
        if d >= 0 {
            total += d as i64;
        }
    }
    println!("{} {}", tail, total);
}
