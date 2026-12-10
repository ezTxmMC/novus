struct Record {
    id: i64,
    name: String,
    score: i64,
    active: bool,
}

fn serialize(items: &[Record]) -> String {
    let mut out = String::with_capacity(items.len() * 64);
    out.push('[');
    for (i, r) in items.iter().enumerate() {
        if i > 0 { out.push(','); }
        out.push_str("{\"id\":");
        out.push_str(&r.id.to_string());
        out.push_str(",\"name\":\"");
        out.push_str(&r.name);
        out.push_str("\",\"score\":");
        out.push_str(&r.score.to_string());
        out.push_str(",\"active\":");
        out.push_str(if r.active { "true" } else { "false" });
        out.push('}');
    }
    out.push(']');
    out
}

struct Parser<'a> {
    s: &'a [u8],
    i: usize,
}

impl<'a> Parser<'a> {
    fn ws(&mut self) {
        while self.i < self.s.len() && self.s[self.i].is_ascii_whitespace() { self.i += 1; }
    }
    fn parse_str(&mut self) -> String {
        self.ws(); self.i += 1;
        let start = self.i;
        while self.s[self.i] != b'"' { self.i += 1; }
        let res = std::str::from_utf8(&self.s[start..self.i]).unwrap().to_string();
        self.i += 1;
        res
    }
    fn parse_num(&mut self) -> i64 {
        self.ws();
        let mut v: i64 = 0;
        while self.i < self.s.len() && self.s[self.i].is_ascii_digit() {
            v = v * 10 + (self.s[self.i] - b'0') as i64;
            self.i += 1;
        }
        v
    }
    fn parse_bool(&mut self) -> bool {
        self.ws();
        if self.s[self.i] == b't' { self.i += 4; true } else { self.i += 5; false }
    }
    fn parse(&mut self) -> Vec<Record> {
        let mut out = Vec::with_capacity(20000);
        self.ws(); self.i += 1;
        loop {
            self.ws();
            if self.s[self.i] == b']' { self.i += 1; break; }
            let mut r = Record { id: 0, name: String::new(), score: 0, active: false };
            self.i += 1;
            loop {
                let k = self.parse_str();
                self.ws(); self.i += 1;
                match k.as_str() {
                    "id" => r.id = self.parse_num(),
                    "name" => r.name = self.parse_str(),
                    "score" => r.score = self.parse_num(),
                    "active" => r.active = self.parse_bool(),
                    _ => {}
                }
                self.ws();
                if self.s[self.i] == b',' { self.i += 1; continue; }
                self.i += 1; break;
            }
            out.push(r);
            self.ws();
            if self.s[self.i] == b',' { self.i += 1; }
        }
        out
    }
}

fn main() {
    let mut items = Vec::with_capacity(20000);
    for i in 0..20000i64 {
        items.push(Record { id: i, name: format!("user_{}", i % 100), score: (i * 17) % 1000, active: i % 2 == 0 });
    }
    let text = serialize(&items);
    let mut p = Parser { s: text.as_bytes(), i: 0 };
    let parsed = p.parse();
    let sum: i64 = parsed.iter().filter(|r| r.active).map(|r| r.score).sum();
    println!("{} {}", parsed.len(), sum);
}
