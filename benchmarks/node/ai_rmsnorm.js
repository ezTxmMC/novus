const rows = 512, cols = 1024;
const x = new Float32Array(rows * cols);
const w = new Float32Array(cols);
const y = new Float32Array(rows * cols);
for (let r = 0; r < rows; r++) {
  for (let c = 0; c < cols; c++) x[r * cols + c] = ((r * 13 + c * 7) % 199 - 99) * 0.02;
}
for (let c = 0; c < cols; c++) w[c] = 0.5 + (c % 50) * 0.02;
let total = 0.0;
for (let rep = 0; rep < 20; rep++) {
  let s = 0.0;
  for (let r = 0; r < rows; r++) {
    const off = r * cols;
    let ss = 0.0;
    for (let c = 0; c < cols; c++) ss += x[off + c] * x[off + c];
    const inv = 1.0 / Math.sqrt(ss / cols + 1e-5);
    for (let c = 0; c < cols; c++) { y[off + c] = x[off + c] * inv * w[c]; s += y[off + c]; }
  }
  total += s;
}
console.log(Math.floor(total / 100.0 + 0.5));
