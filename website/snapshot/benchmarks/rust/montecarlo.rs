fn main() {
    let mut seed: i64 = 123456789;
    let mut inside: i64 = 0;
    for _ in 0..10_000_000 {
        seed = (seed * 48271) % 2147483647;
        let x = (seed as f64) / 2147483647.0;
        seed = (seed * 48271) % 2147483647;
        let y = (seed as f64) / 2147483647.0;
        if x * x + y * y <= 1.0 {
            inside += 1;
        }
    }
    println!("{}", inside);
}
