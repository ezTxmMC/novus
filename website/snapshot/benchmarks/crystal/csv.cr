doc = String.build(100_000 * 16) do |io|
  100_000.times do |i|
    io << '\n' if i > 0
    io << "dept_" << (i % 20) << ',' << ((i * 37) % 500) << ',' << (i % 5)
  end
end
totals = Hash(String, Int64).new(0_i64)
grand = 0_i64
doc.each_line do |line|
  cols = line.split(',')
  val = cols[1].to_i64 * (cols[2].to_i64 + 1)
  totals[cols[0]] += val
  grand += val
end
puts "#{totals.size} #{totals["dept_0"]} #{grand}"
