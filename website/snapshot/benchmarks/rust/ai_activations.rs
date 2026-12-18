fn main() {
    let n: usize = 512 * 1024;
    let mut x = vec![0.0f32; n];
    let mut r = vec![0.0f32; n];
    let mut s = vec![0.0f32; n];
    let mut si = vec![0.0f32; n];
    let mut g = vec![0.0f32; n];
    for i in 0..n {
        x[i] = ((i % 401) as i32 - 200) as f32 * 0.02;
    }
    let mut total: f64 = 0.0;
    for _ in 0..10 {
        for i in 0..n { r[i] = if x[i] > 0.0 { x[i] } else { 0.0 }; }
        for i in 0..n { s[i] = 1.0 / (1.0 + (-x[i]).exp()); }
        for i in 0..n { si[i] = x[i] / (1.0 + (-x[i]).exp()); }
        for i in 0..n {
            let v = x[i];
            g[i] = 0.5 * v * (1.0 + (0.7978845608f32 * (v + 0.044715 * v * v * v)).tanh());
        }
        let mut sr = 0.0f64;
        let mut ss = 0.0f64;
        let mut ssi = 0.0f64;
        let mut sg = 0.0f64;
        for i in 0..n {
            sr += r[i] as f64;
            ss += s[i] as f64;
            ssi += si[i] as f64;
            sg += g[i] as f64;
        }
        total += sr + ss + ssi + sg;
    }
    println!("{}", (total / 2000.0 + 0.5).floor() as i64);
}
