const OFFSET = 14695981039346656037n;
const PRIME = 1099511628211n;
const MASK64 = 0xFFFFFFFFFFFFFFFFn;

function fnv1a(s) {
    let h = OFFSET;
    for (let i = 0; i < s.length; i++) {
        h ^= BigInt(s.charCodeAt(i));
        h = (h * PRIME) & MASK64;
    }
    return Number((h >> 2n) & 0xFFFFFFFFn);
}

let acc = 0;
for (let i = 0; i < 500000; i++) {
    acc = (acc + fnv1a(`user:session:key:${i}`)) % 1000000007;
}
console.log(acc);
