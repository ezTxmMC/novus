const block =
    "let value_0 = (alpha + 12345) * 67 - \"hello world\";\n" +
    "if (count >= 42 && ready != false) { total = total + 1; }\n" +
    "return compute(item_9, \"text_literal\", 98765);\n" +
    "// comment line with words 12345\n";
const src = Buffer.from(block.repeat(25000), "utf8");
const n = src.length;
let i = 0;
let ids = 0, nums = 0, strs = 0, ops = 0;
while (i < n) {
    const c = src[i];
    if (c === 32 || c === 9 || c === 10 || c === 13) {
        i++;
    } else if (c === 47 && i + 1 < n && src[i + 1] === 47) {
        i += 2;
        while (i < n && src[i] !== 10) i++;
    } else if (c === 34) {
        i++;
        while (i < n && src[i] !== 34) i++;
        if (i < n) i++;
        strs++;
    } else if (c >= 48 && c <= 57) {
        i++;
        while (i < n && src[i] >= 48 && src[i] <= 57) i++;
        nums++;
    } else if ((c >= 65 && c <= 90) || (c >= 97 && c <= 122) || c === 95) {
        i++;
        while (i < n) {
            const d = src[i];
            if ((d >= 65 && d <= 90) || (d >= 97 && d <= 122) || (d >= 48 && d <= 57) || d === 95) i++;
            else break;
        }
        ids++;
    } else {
        ops++;
        i++;
    }
}
console.log(`${ids} ${nums} ${strs} ${ops}`);
