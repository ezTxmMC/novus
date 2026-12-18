const rows = 512, cols = 1024;
const x = new Float32Array(rows * cols);
const y = new Float32Array(rows * cols);
for (let r = 0; r < rows; r++) {
  for (let c = 0; c < cols; c++) x[r * cols + c] = ((r * 17 + c * 31) % 251 - 125) * 0.03;
}
let total = 0.0;
for (let rep = 0; rep < 15; rep++) {
  let sumAll = 0.0;
  for (let r = 0; r < rows; r++) {
    const off = r * cols;
    let mx = x[off];
    for (let c = 1; c < cols; c++) if (x[off + c] > mx) mx = x[off + c];
    let s = 0.0;
    for (let c = 0; c < cols; c++) { const e = Math.exp(x[off + c] - mx); y[off + c] = e; s += e; }
    const inv = 1.0 / s;
    for (let c = 0; c < cols; c++) { y[off + c] *= inv; sumAll += y[off + c]; }
  }
  total += sumAll + y[0] * 1000.0 + y[(rows - 1) * cols + (cols - 1)] * 1000.0;
}
console.log(Math.floor(total + 0.5));
