const limit = 2000000;
const flags = new Uint8Array(limit + 1);
flags.fill(1);
for (let p = 2; p * p <= limit; p++) {
  if (flags[p] === 1) {
    for (let m = p * p; m <= limit; m += p) flags[m] = 0;
  }
}
let count = 0;
for (let k = 2; k <= limit; k++) count += flags[k];
console.log(count);
