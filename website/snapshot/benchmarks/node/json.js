const items = [];
for (let i = 0; i < 20000; i++) {
  items.push({ id: i, name: "user_" + (i % 100), score: (i * 17) % 1000, active: i % 2 === 0 });
}
const text = JSON.stringify(items);
const parsed = JSON.parse(text);
let sum = 0;
for (const item of parsed) {
  if (item.active) sum += item.score;
}
console.log(`${parsed.length} ${sum}`);
