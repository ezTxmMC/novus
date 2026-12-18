const n = 512;
const a = new Float32Array(n * n);
const b = new Float32Array(n * n);
const c = new Float32Array(n * n);
for (let i = 0; i < n; i++) {
  for (let j = 0; j < n; j++) {
    a[i * n + j] = ((i * 7 + j * 13) % 97 - 48) * 0.01;
    b[i * n + j] = ((i * 11 + j * 3) % 89 - 44) * 0.01;
  }
}
for (let i = 0; i < n; i++) {
  const row = i * n;
  for (let k = 0; k < n; k++) {
    const av = a[row + k];
    const brow = k * n;
    for (let j = 0; j < n; j++) {
      c[row + j] += av * b[brow + j];
    }
  }
}
let sum = 0.0;
for (let i = 0; i < c.length; i++) sum += c[i];
console.log(Math.floor(sum + 0.5));
