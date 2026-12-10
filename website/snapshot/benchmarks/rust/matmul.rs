fn main() {
    let n = 200usize;
    let mut a = vec![0.0f64; n * n];
    let mut b = vec![0.0f64; n * n];
    for i in 0..n {
        for j in 0..n {
            a[i * n + j] = ((i * 3 + j * 7) % 100) as f64 / 100.0;
            b[i * n + j] = ((i * 5 + j * 11) % 100) as f64 / 100.0;
        }
    }
    let mut total = 0.0f64;
    for i in 0..n {
        let row = i * n;
        for j in 0..n {
            let mut sum = 0.0f64;
            for k in 0..n {
                sum += a[row + k] * b[k * n + j];
            }
            total += sum;
        }
    }
    println!("{}", total.round() as i64);
}
