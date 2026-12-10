function escapeHtml(s) {
  return s
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

const parts = [];
for (let i = 0; i < 50000; i++) {
  const title = (i % 4 === 0)
    ? `Item #${i} <tag & "quote" 'single'>`
    : `Item #${i} plain text`;
  parts.push(`<article data-id="${i}"><h2>${escapeHtml(title)}</h2></article>`);
}
const doc = parts.join("");
console.log(doc.length);
