rows = 512
cols = 1024
x = Slice(Float32).new(rows * cols, 0.0_f32)
w = Slice(Float32).new(cols, 0.0_f32)
y = Slice(Float32).new(rows * cols, 0.0_f32)
rows.times do |r|
  cols.times { |c| x[r * cols + c] = (((r * 13 + c * 7) % 199) - 99).to_f32 * 0.02_f32 }
end
cols.times { |c| w[c] = 0.5_f32 + (c % 50).to_f32 * 0.02_f32 }
total = 0.0_f64
20.times do
  s = 0.0_f64
  rows.times do |r|
    off = r * cols
    ss = 0.0_f32
    cols.times { |c| v = x[off + c]; ss += v * v }
    inv = 1.0_f32 / Math.sqrt(ss / cols.to_f32 + 1e-5_f32)
    cols.times { |c| y[off + c] = x[off + c] * inv * w[c]; s += y[off + c].to_f64 }
  end
  total += s
end
puts (total / 100.0 + 0.5).floor.to_i64
