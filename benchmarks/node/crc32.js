const zlib = require("zlib");

const base = "novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef";
let acc = 0;
for (let i = 0; i < 100000; i++) {
    acc = (acc + (zlib.crc32(`${base}-${i}`) >>> 0)) % 1000000007;
}
console.log(acc);
