fn main() {
    let n: usize = 512 * 1024;
    let mut a = vec![0.0f32; n];
    let mut b = vec![0.0f32; n];
    let mut c = vec![0.0f32; n];
    for i in 0..n {
        a[i] = (((i * 3) % 101) as i32 - 50) as f32 * 0.01;
        b[i] = (((i * 7) % 97) as i32 - 48) as f32 * 0.01;
        c[i] = (((i * 11) % 89) as i32 - 44) as f32 * 0.01;
    }
    for _ in 0..40 {
        for i in 0..n { a[i] += b[i]; }
        for i in 0..n { a[i] *= 0.95; }
        for i in 0..n { a[i] += 0.25 * c[i]; }
    }
    let sum: f64 = a.iter().map(|&v| v as f64).sum();
    println!("{}", (sum / 10.0 + 0.5).floor() as i64);
}
