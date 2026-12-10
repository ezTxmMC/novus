const n = 200;
const a = new Float64Array(n * n);
const b = new Float64Array(n * n);
for (let i = 0; i < n; i++) {
  for (let j = 0; j < n; j++) {
    a[i * n + j] = ((i * 3 + j * 7) % 100) / 100.0;
    b[i * n + j] = ((i * 5 + j * 11) % 100) / 100.0;
  }
}
let total = 0.0;
for (let i = 0; i < n; i++) {
  const row = i * n;
  for (let j = 0; j < n; j++) {
    let sum = 0.0;
    for (let k = 0; k < n; k++) sum += a[row + k] * b[k * n + j];
    total += sum;
  }
}
console.log(Math.round(total));
