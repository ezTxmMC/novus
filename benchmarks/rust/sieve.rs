fn main() {
    let limit: usize = 2_000_000;
    let mut flags = vec![true; limit + 1];
    let mut p = 2;
    while p * p <= limit {
        if flags[p] {
            let mut m = p * p;
            while m <= limit {
                flags[m] = false;
                m += p;
            }
        }
        p += 1;
    }
    let count = flags[2..=limit].iter().filter(|&&x| x).count();
    println!("{}", count);
}
