fn matmul(a: &[f32], b: &[f32], c: &mut [f32], m: usize, n: usize, k: usize) {
    c.fill(0.0);
    for i in 0..m {
        for kk in 0..k {
            let av = a[i * k + kk];
            for j in 0..n {
                c[i * n + j] += av * b[kk * n + j];
            }
        }
    }
}

fn transpose(a: &[f32], out: &mut [f32], r: usize, c: usize) {
    for i in 0..r {
        for j in 0..c {
            out[j * r + i] = a[i * c + j];
        }
    }
}

fn adamw(p: &mut [f32], g: &[f32], m: &mut [f32], v: &mut [f32], step: i32) {
    let (lr, b1, b2, eps, wd) = (0.05f32, 0.9f32, 0.999f32, 1e-8f32, 0.01f32);
    let bc1 = 1.0 - b1.powi(step);
    let bc2 = 1.0 - b2.powi(step);
    for i in 0..p.len() {
        let gi = g[i];
        m[i] = b1 * m[i] + (1.0 - b1) * gi;
        v[i] = b2 * v[i] + (1.0 - b2) * gi * gi;
        p[i] = p[i] * (1.0 - lr * wd) - lr * (m[i] / bc1) / ((v[i] / bc2).sqrt() + eps);
    }
}

fn main() {
    let (b, d, h, c) = (64usize, 128usize, 256usize, 32usize);
    let mut x = vec![0.0f32; b * d];
    let mut xt = vec![0.0f32; d * b];
    let mut w1 = vec![0.0f32; d * h];
    let mut w2 = vec![0.0f32; h * c];
    let mut w2t = vec![0.0f32; c * h];
    let mut m1 = vec![0.0f32; d * h];
    let mut v1 = vec![0.0f32; d * h];
    let mut m2 = vec![0.0f32; h * c];
    let mut v2 = vec![0.0f32; h * c];
    let mut h_pre = vec![0.0f32; b * h];
    let mut hv = vec![0.0f32; b * h];
    let mut ht = vec![0.0f32; h * b];
    let mut logits = vec![0.0f32; b * c];
    let mut d_logits = vec![0.0f32; b * c];
    let mut d_w2 = vec![0.0f32; h * c];
    let mut d_h = vec![0.0f32; b * h];
    let mut d_h_pre = vec![0.0f32; b * h];
    let mut d_w1 = vec![0.0f32; d * h];
    let mut targets = vec![0usize; b];

    for i in 0..b {
        targets[i] = (i * 5 + 3) % c;
        for j in 0..d { x[i * d + j] = (((i * 19 + j * 7) % 97) as i32 - 48) as f32 * 0.02; }
    }
    for i in 0..d {
        for j in 0..h { w1[i * h + j] = (((i * 11 + j * 23) % 89) as i32 - 44) as f32 * 0.015; }
    }
    for i in 0..h {
        for j in 0..c { w2[i * c + j] = (((i * 29 + j * 13) % 83) as i32 - 41) as f32 * 0.015; }
    }
    transpose(&x, &mut xt, b, d);

    let (mut first_loss, mut last_loss) = (0.0f64, 0.0f64);
    for step in 1..=20 {
        matmul(&x, &w1, &mut h_pre, b, h, d);
        for i in 0..b * h { hv[i] = h_pre[i] / (1.0 + (-h_pre[i]).exp()); }
        matmul(&hv, &w2, &mut logits, b, c, h);
        let mut loss = 0.0f64;
        let inv_b = 1.0 / b as f32;
        for r in 0..b {
            let off = r * c;
            let mut mx = logits[off];
            for j in 1..c { if logits[off + j] > mx { mx = logits[off + j]; } }
            let mut s = 0.0f32;
            for j in 0..c { let e = (logits[off + j] - mx).exp(); d_logits[off + j] = e; s += e; }
            let inv = 1.0 / s;
            for j in 0..c { d_logits[off + j] *= inv; }
            let pt = d_logits[off + targets[r]].max(1e-12);
            loss -= (pt as f64).ln();
            for j in 0..c { d_logits[off + j] *= inv_b; }
            d_logits[off + targets[r]] -= inv_b;
        }
        loss /= b as f64;
        if step == 1 { first_loss = loss; }
        last_loss = loss;

        transpose(&hv, &mut ht, b, h);
        matmul(&ht, &d_logits, &mut d_w2, h, c, b);
        transpose(&w2, &mut w2t, h, c);
        matmul(&d_logits, &w2t, &mut d_h, b, h, c);
        for i in 0..b * h {
            let xv = h_pre[i];
            let sig = 1.0 / (1.0 + (-xv).exp());
            d_h_pre[i] = d_h[i] * sig * (1.0 + xv * (1.0 - sig));
        }
        matmul(&xt, &d_h_pre, &mut d_w1, d, h, b);
        adamw(&mut w1, &d_w1, &mut m1, &mut v1, step);
        adamw(&mut w2, &d_w2, &mut m2, &mut v2, step);
    }
    println!("{} {}", (first_loss * 100.0 + 0.5).floor() as i64, (last_loss * 100.0 + 0.5).floor() as i64);
}
