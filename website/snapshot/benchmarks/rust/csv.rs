use std::collections::HashMap;

fn main() {
    let mut doc = String::with_capacity(100_000 * 16);
    for i in 0..100_000usize {
        if i > 0 { doc.push('\n'); }
        doc.push_str("dept_");
        doc.push_str(&(i % 20).to_string());
        doc.push(',');
        doc.push_str(&((i * 37) % 500).to_string());
        doc.push(',');
        doc.push_str(&(i % 5).to_string());
    }
    let mut totals: HashMap<&str, i64> = HashMap::new();
    let mut grand: i64 = 0;
    for line in doc.split('\n') {
        let mut it = line.split(',');
        let dept = it.next().unwrap();
        let a: i64 = it.next().unwrap().parse().unwrap();
        let b: i64 = it.next().unwrap().parse().unwrap();
        let val = a * (b + 1);
        *totals.entry(dept).or_insert(0) += val;
        grand += val;
    }
    println!("{} {} {}", totals.len(), totals["dept_0"], grand);
}
