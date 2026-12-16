fn main() {
    let block = concat!(
        "let value_0 = (alpha + 12345) * 67 - \"hello world\";\n",
        "if (count >= 42 && ready != false) { total = total + 1; }\n",
        "return compute(item_9, \"text_literal\", 98765);\n",
        "// comment line with words 12345\n",
    );
    let src = block.repeat(25_000);
    let b = src.as_bytes();
    let n = b.len();
    let mut i = 0usize;
    let (mut ids, mut nums, mut strs, mut ops) = (0i64, 0i64, 0i64, 0i64);
    while i < n {
        let c = b[i];
        if c == b' ' || c == b'\t' || c == b'\n' || c == b'\r' {
            i += 1;
        } else if c == b'/' && i + 1 < n && b[i + 1] == b'/' {
            i += 2;
            while i < n && b[i] != b'\n' { i += 1; }
        } else if c == b'"' {
            i += 1;
            while i < n && b[i] != b'"' { i += 1; }
            if i < n { i += 1; }
            strs += 1;
        } else if c.is_ascii_digit() {
            i += 1;
            while i < n && b[i].is_ascii_digit() { i += 1; }
            nums += 1;
        } else if c.is_ascii_alphabetic() || c == b'_' {
            i += 1;
            while i < n && (b[i].is_ascii_alphanumeric() || b[i] == b'_') { i += 1; }
            ids += 1;
        } else {
            ops += 1;
            i += 1;
        }
    }
    println!("{} {} {} {}", ids, nums, strs, ops);
}
