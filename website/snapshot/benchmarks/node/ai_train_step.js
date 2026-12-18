function matmul(a, b, c, m, n, k) {
  c.fill(0);
  for (let i = 0; i < m; i++) {
    for (let kk = 0; kk < k; kk++) {
      const av = a[i * k + kk];
      for (let j = 0; j < n; j++) c[i * n + j] += av * b[kk * n + j];
    }
  }
}

function transpose(a, out, r, c) {
  for (let i = 0; i < r; i++) for (let j = 0; j < c; j++) out[j * r + i] = a[i * c + j];
}

function adamw(p, g, m, v, step) {
  const lr = 0.05, b1 = 0.9, b2 = 0.999, eps = 1e-8, wd = 0.01;
  const bc1 = 1.0 - Math.pow(b1, step), bc2 = 1.0 - Math.pow(b2, step);
  for (let i = 0; i < p.length; i++) {
    const gi = g[i];
    m[i] = b1 * m[i] + (1.0 - b1) * gi;
    v[i] = b2 * v[i] + (1.0 - b2) * gi * gi;
    p[i] = p[i] * (1.0 - lr * wd) - lr * (m[i] / bc1) / (Math.sqrt(v[i] / bc2) + eps);
  }
}

const B = 64, D = 128, H = 256, C = 32;
const x = new Float32Array(B * D), xT = new Float32Array(D * B);
const w1 = new Float32Array(D * H), w2 = new Float32Array(H * C), w2T = new Float32Array(C * H);
const m1 = new Float32Array(D * H), v1 = new Float32Array(D * H), m2 = new Float32Array(H * C), v2 = new Float32Array(H * C);
const hPre = new Float32Array(B * H), h = new Float32Array(B * H), hT = new Float32Array(H * B);
const logits = new Float32Array(B * C), dLogits = new Float32Array(B * C);
const dW2 = new Float32Array(H * C), dH = new Float32Array(B * H), dHPre = new Float32Array(B * H), dW1 = new Float32Array(D * H);
const targets = new Int32Array(B);

for (let i = 0; i < B; i++) {
  targets[i] = (i * 5 + 3) % C;
  for (let j = 0; j < D; j++) x[i * D + j] = ((i * 19 + j * 7) % 97 - 48) * 0.02;
}
for (let i = 0; i < D; i++) for (let j = 0; j < H; j++) w1[i * H + j] = ((i * 11 + j * 23) % 89 - 44) * 0.015;
for (let i = 0; i < H; i++) for (let j = 0; j < C; j++) w2[i * C + j] = ((i * 29 + j * 13) % 83 - 41) * 0.015;
transpose(x, xT, B, D);

let firstLoss = 0, lastLoss = 0;
const invB = 1.0 / B;
for (let step = 1; step <= 20; step++) {
  matmul(x, w1, hPre, B, H, D);
  for (let i = 0; i < B * H; i++) h[i] = hPre[i] / (1.0 + Math.exp(-hPre[i]));
  matmul(h, w2, logits, B, C, H);
  let loss = 0.0;
  for (let r = 0; r < B; r++) {
    const off = r * C;
    let mx = logits[off];
    for (let c = 1; c < C; c++) if (logits[off + c] > mx) mx = logits[off + c];
    let s = 0.0;
    for (let c = 0; c < C; c++) { const e = Math.exp(logits[off + c] - mx); dLogits[off + c] = e; s += e; }
    const inv = 1.0 / s;
    for (let c = 0; c < C; c++) dLogits[off + c] *= inv;
    const pt = Math.max(dLogits[off + targets[r]], 1e-12);
    loss -= Math.log(pt);
    for (let c = 0; c < C; c++) dLogits[off + c] *= invB;
    dLogits[off + targets[r]] -= invB;
  }
  loss /= B;
  if (step === 1) firstLoss = loss;
  lastLoss = loss;

  transpose(h, hT, B, H);
  matmul(hT, dLogits, dW2, H, C, B);
  transpose(w2, w2T, H, C);
  matmul(dLogits, w2T, dH, B, H, C);
  for (let i = 0; i < B * H; i++) {
    const xv = hPre[i], sig = 1.0 / (1.0 + Math.exp(-xv));
    dHPre[i] = dH[i] * sig * (1.0 + xv * (1.0 - sig));
  }
  matmul(xT, dHPre, dW1, D, H, B);
  adamw(w1, dW1, m1, v1, step);
  adamw(w2, dW2, m2, v2, step);
}
console.log(`${Math.floor(firstLoss * 100.0 + 0.5)} ${Math.floor(lastLoss * 100.0 + 0.5)}`);
