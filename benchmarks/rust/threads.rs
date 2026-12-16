use std::thread;

fn worker(start: i64, count: i64) -> i64 {
    let mut acc: i64 = 0;
    let stop = start + count;
    let mut i = start;
    while i < stop {
        acc += (i * 31 + 7) % 997;
        i += 1;
    }
    acc
}

fn main() {
    let chunk: i64 = 25_000_000;
    let t0 = thread::spawn(move || worker(0, chunk));
    let t1 = thread::spawn(move || worker(chunk, chunk));
    let t2 = thread::spawn(move || worker(chunk * 2, chunk));
    let t3 = thread::spawn(move || worker(chunk * 3, chunk));
    let total = t0.join().unwrap() + t1.join().unwrap() + t2.join().unwrap() + t3.join().unwrap();
    println!("{}", total);
}
