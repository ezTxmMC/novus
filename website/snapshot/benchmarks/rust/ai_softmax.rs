fn main() {
    let rows: usize = 512;
    let cols: usize = 1024;
    let mut x = vec![0.0f32; rows * cols];
    let mut y = vec![0.0f32; rows * cols];
    for r in 0..rows {
        for c in 0..cols {
            x[r * cols + c] = (((r * 17 + c * 31) % 251) as i32 - 125) as f32 * 0.03;
        }
    }
    let mut total: f64 = 0.0;
    for _ in 0..15 {
        let mut sum_all = 0.0f64;
        for r in 0..rows {
            let off = r * cols;
            let xr = &x[off..off + cols];
            let yr = &mut y[off..off + cols];
            let mut mx = xr[0];
            for &v in &xr[1..] { if v > mx { mx = v; } }
            let mut s = 0.0f32;
            for c in 0..cols {
                let e = (xr[c] - mx).exp();
                yr[c] = e;
                s += e;
            }
            let inv = 1.0 / s;
            for c in 0..cols {
                yr[c] *= inv;
                sum_all += yr[c] as f64;
            }
        }
        total += sum_all + y[0] as f64 * 1000.0 + y[(rows - 1) * cols + (cols - 1)] as f64 * 1000.0;
    }
    println!("{}", (total + 0.5).floor() as i64);
}
