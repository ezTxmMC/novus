let seed = 123456789;
let inside = 0;
for (let i = 0; i < 10000000; i++) {
    seed = (seed * 48271) % 2147483647;
    const x = seed / 2147483647.0;
    seed = (seed * 48271) % 2147483647;
    const y = seed / 2147483647.0;
    if (x * x + y * y <= 1.0) {
        inside++;
    }
}
console.log(inside);
