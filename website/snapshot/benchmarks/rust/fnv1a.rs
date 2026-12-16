fn fnv1a(bytes: &[u8]) -> u64 {
    let mut h: u64 = 14695981039346656037;
    for &b in bytes {
        h ^= b as u64;
        h = h.wrapping_mul(1099511628211);
    }
    h >> 2
}

fn main() {
    let mut acc: u64 = 0;
    for i in 0..500_000 {
        let key = format!("user:session:key:{}", i);
        let h = fnv1a(key.as_bytes());
        acc = (acc + (h & 0xFFFFFFFF)) % 1_000_000_007;
    }
    println!("{}", acc);
}
