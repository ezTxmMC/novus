use std::fmt::Write;

fn push_escaped(out: &mut String, s: &str) {
    for c in s.chars() {
        match c {
            '&' => out.push_str("&amp;"),
            '<' => out.push_str("&lt;"),
            '>' => out.push_str("&gt;"),
            '"' => out.push_str("&quot;"),
            '\'' => out.push_str("&#39;"),
            _ => out.push(c),
        }
    }
}

fn main() {
    let mut doc = String::with_capacity(3_500_000);
    doc.push_str("<!doctype html><html><head><title>Dashboard</title></head><body><table><tbody>");
    let mut active = 0usize;
    let mut name = String::with_capacity(48);
    for i in 0..25_000usize {
        let is_on = i % 3 != 0;
        let (badge, cls) = if is_on {
            active += 1;
            ("online", "row active")
        } else {
            ("idle", "row idle")
        };
        name.clear();
        if i % 5 == 0 {
            let _ = write!(name, "Node #{} <prod & \"eu\">", i);
        } else {
            let _ = write!(name, "Node #{} worker", i);
        }
        let score = (i * 17 + 23) % 1000;
        let _ = write!(doc, "<tr class=\"{}\" data-id=\"{}\"><td>", cls, i);
        push_escaped(&mut doc, &name);
        let _ = write!(doc, "</td><td><span class=\"badge\">{}</span></td><td>{}</td></tr>", badge, score);
    }
    let _ = write!(doc, "</tbody><tfoot><tr><td colspan=\"3\">Active: {}</td></tr></tfoot></table></body></html>", active);
    println!("{} {}", doc.len(), active);
}
