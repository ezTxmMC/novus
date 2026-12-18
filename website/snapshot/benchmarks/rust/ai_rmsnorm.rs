fn main() {
    let rows: usize = 512;
    let cols: usize = 1024;
    let mut x = vec![0.0f32; rows * cols];
    let mut w = vec![0.0f32; cols];
    let mut y = vec![0.0f32; rows * cols];
    for r in 0..rows {
        for c in 0..cols {
            x[r * cols + c] = (((r * 13 + c * 7) % 199) as i32 - 99) as f32 * 0.02;
        }
    }
    for c in 0..cols { w[c] = 0.5 + (c % 50) as f32 * 0.02; }
    let mut total: f64 = 0.0;
    for _ in 0..20 {
        let mut s = 0.0f64;
        for r in 0..rows {
            let off = r * cols;
            let xr = &x[off..off + cols];
            let yr = &mut y[off..off + cols];
            let mut ss = 0.0f32;
            for c in 0..cols { ss += xr[c] * xr[c]; }
            let inv = 1.0 / (ss / cols as f32 + 1e-5).sqrt();
            for c in 0..cols {
                yr[c] = xr[c] * inv * w[c];
                s += yr[c] as f64;
            }
        }
        total += s;
    }
    println!("{}", (total / 100.0 + 0.5).floor() as i64);
}
