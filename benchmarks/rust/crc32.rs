fn make_table() -> [u32; 256] {
    let mut t = [0u32; 256];
    for i in 0..256u32 {
        let mut c = i;
        for _ in 0..8 {
            c = (c >> 1) ^ (0xEDB88320u32 & (0u32.wrapping_sub(c & 1)));
        }
        t[i as usize] = c;
    }
    t
}

fn crc32(bytes: &[u8], table: &[u32; 256]) -> u32 {
    let mut crc = 0xFFFFFFFFu32;
    for &b in bytes {
        crc = table[((crc ^ b as u32) & 0xFF) as usize] ^ (crc >> 8);
    }
    crc ^ 0xFFFFFFFFu32
}

fn main() {
    let table = make_table();
    let base = "novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef";
    let mut acc = 0u64;
    for i in 0..100_000 {
        let msg = format!("{}-{}", base, i);
        acc = (acc + crc32(msg.as_bytes(), &table) as u64) % 1_000_000_007;
    }
    println!("{}", acc);
}
