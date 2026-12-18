const n = 512 * 1024;
const x = new Float32Array(n);
const r = new Float32Array(n);
const s = new Float32Array(n);
const si = new Float32Array(n);
const g = new Float32Array(n);
for (let i = 0; i < n; i++) x[i] = (i % 401 - 200) * 0.02;
let total = 0.0;
for (let rep = 0; rep < 10; rep++) {
  for (let i = 0; i < n; i++) r[i] = x[i] > 0 ? x[i] : 0;
  for (let i = 0; i < n; i++) s[i] = 1.0 / (1.0 + Math.exp(-x[i]));
  for (let i = 0; i < n; i++) si[i] = x[i] / (1.0 + Math.exp(-x[i]));
  for (let i = 0; i < n; i++) {
    const v = x[i];
    g[i] = 0.5 * v * (1.0 + Math.tanh(0.7978845608 * (v + 0.044715 * v * v * v)));
  }
  let sr = 0, ss = 0, ssi = 0, sg = 0;
  for (let i = 0; i < n; i++) { sr += r[i]; ss += s[i]; ssi += si[i]; sg += g[i]; }
  total += sr + ss + ssi + sg;
}
console.log(Math.floor(total / 2000.0 + 0.5));
