rows = 512
cols = 1024
x = Slice(Float32).new(rows * cols, 0.0_f32)
y = Slice(Float32).new(rows * cols, 0.0_f32)
rows.times do |r|
  cols.times { |c| x[r * cols + c] = (((r * 17 + c * 31) % 251) - 125).to_f32 * 0.03_f32 }
end
total = 0.0_f64
15.times do
  sum_all = 0.0_f64
  rows.times do |r|
    off = r * cols
    mx = x[off]
    (1...cols).each { |c| v = x[off + c]; mx = v if v > mx }
    s = 0.0_f32
    cols.times { |c| e = Math.exp(x[off + c] - mx); y[off + c] = e; s += e }
    inv = 1.0_f32 / s
    cols.times { |c| y[off + c] *= inv; sum_all += y[off + c].to_f64 }
  end
  total += sum_all + y[0].to_f64 * 1000.0 + y[(rows - 1) * cols + (cols - 1)].to_f64 * 1000.0
end
puts (total + 0.5).floor.to_i64
