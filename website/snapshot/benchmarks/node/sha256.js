const crypto = require("crypto");

let zeros = 0;
let last = "";
for (let i = 0; i < 50000; i++) {
  last = crypto.createHash("sha256").update("novus-bench-message-" + i).digest("hex");
  if (last[0] === "0") zeros++;
}
console.log(`${zeros} ${last.slice(0, 16)}`);
