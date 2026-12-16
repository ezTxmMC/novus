def worker(start : Int64, count : Int64) : Int64
  acc = 0_i64
  i = start
  stop = start + count
  while i < stop
    acc += (i * 31 + 7) % 997
    i += 1
  end
  acc
end

chunk = 25_000_000_i64
ch = Channel(Int64).new(4)
4.times do |w|
  s = w.to_i64 * chunk
  spawn { ch.send(worker(s, chunk)) }
end
total = 0_i64
4.times { total += ch.receive }
puts total
