function escapeHtml(s) {
    return s.replace(/[&<>"']/g, (c) => {
        switch (c) {
            case "&": return "&amp;";
            case "<": return "&lt;";
            case ">": return "&gt;";
            case "\"": return "&quot;";
            default: return "&#39;";
        }
    });
}

const parts = ["<!doctype html><html><head><title>Dashboard</title></head><body><table><tbody>"];
let active = 0;
for (let i = 0; i < 25000; i++) {
    const isOn = (i % 3 !== 0);
    if (isOn) active++;
    const badge = isOn ? "online" : "idle";
    const cls = isOn ? "row active" : "row idle";
    const name = (i % 5 === 0) ? `Node #${i} <prod & "eu">` : `Node #${i} worker`;
    const score = (i * 17 + 23) % 1000;
    parts.push(`<tr class="${cls}" data-id="${i}"><td>${escapeHtml(name)}</td><td><span class="badge">${badge}</span></td><td>${score}</td></tr>`);
}
parts.push(`</tbody><tfoot><tr><td colspan="3">Active: ${active}</td></tr></tfoot></table></body></html>`);
const doc = parts.join("");
console.log(`${doc.length} ${active}`);
