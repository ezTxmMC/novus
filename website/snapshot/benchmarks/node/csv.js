const rows = [];
for (let i = 0; i < 100000; i++) {
  rows.push(`dept_${i % 20},${(i * 37) % 500},${i % 5}`);
}
const doc = rows.join("\n");
const totals = new Map();
let grand = 0;
for (const line of doc.split("\n")) {
  const cols = line.split(",");
  const val = Number(cols[1]) * (Number(cols[2]) + 1);
  totals.set(cols[0], (totals.get(cols[0]) || 0) + val);
  grand += val;
}
console.log(`${totals.size} ${totals.get("dept_0")} ${grand}`);
