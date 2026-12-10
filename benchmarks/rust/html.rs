fn escape_into(out: &mut String, s: &str) {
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
    let mut doc = String::with_capacity(50_000 * 80);
    for i in 0..50_000 {
        let title = if i % 4 == 0 {
            format!("Item #{} <tag & \"quote\" 'single'>", i)
        } else {
            format!("Item #{} plain text", i)
        };
        doc.push_str("<article data-id=\"");
        doc.push_str(&i.to_string());
        doc.push_str("\"><h2>");
        escape_into(&mut doc, &title);
        doc.push_str("</h2></article>");
    }
    println!("{}", doc.len());
}
