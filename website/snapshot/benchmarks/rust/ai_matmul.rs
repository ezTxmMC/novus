fn main() {
    let n: usize = 512;
    let mut a = vec![0.0f32; n * n];
    let mut b = vec![0.0f32; n * n];
    let mut c = vec![0.0f32; n * n];
    for i in 0..n {
        for j in 0..n {
            a[i * n + j] = (((i * 7 + j * 13) % 97) as i32 - 48) as f32 * 0.01;
            b[i * n + j] = (((i * 11 + j * 3) % 89) as i32 - 44) as f32 * 0.01;
        }
    }
    for i in 0..n {
        let row = i * n;
        for k in 0..n {
            let av = a[row + k];
            let brow = k * n;
            for j in 0..n {
                c[row + j] += av * b[brow + j];
            }
        }
    }
    let sum: f64 = c.iter().map(|&v| v as f64).sum();
    println!("{}", (sum + 0.5).floor() as i64);
}
