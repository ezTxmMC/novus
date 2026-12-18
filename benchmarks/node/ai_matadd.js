const n = 512 * 1024;
const a = new Float32Array(n);
const b = new Float32Array(n);
const c = new Float32Array(n);
for (let i = 0; i < n; i++) {
  a[i] = ((i * 3) % 101 - 50) * 0.01;
  b[i] = ((i * 7) % 97 - 48) * 0.01;
  c[i] = ((i * 11) % 89 - 44) * 0.01;
}
for (let rep = 0; rep < 40; rep++) {
  for (let i = 0; i < n; i++) a[i] += b[i];
  for (let i = 0; i < n; i++) a[i] *= 0.95;
  for (let i = 0; i < n; i++) a[i] += 0.25 * c[i];
}
let sum = 0.0;
for (let i = 0; i < n; i++) sum += a[i];
console.log(Math.floor(sum / 10.0 + 0.5));
