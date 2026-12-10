function makeTree(depth) {
  if (depth === 0) return { left: null, right: null };
  return { left: makeTree(depth - 1), right: makeTree(depth - 1) };
}

function checkTree(n) {
  if (n.left === null) return 1;
  return 1 + checkTree(n.left) + checkTree(n.right);
}

const maxDepth = 15;
let total = checkTree(makeTree(maxDepth + 1));
const longLived = makeTree(maxDepth);
for (let depth = 4; depth <= maxDepth; depth += 2) {
  const iterations = 1 << (maxDepth - depth + 4);
  let check = 0;
  for (let i = 0; i < iterations; i++) check += checkTree(makeTree(depth));
  total += check;
}
total += checkTree(longLived);
console.log(total);
