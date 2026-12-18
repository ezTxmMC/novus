n = 512 * 1024
x = Slice(Float32).new(n, 0.0_f32)
r = Slice(Float32).new(n, 0.0_f32)
s = Slice(Float32).new(n, 0.0_f32)
si = Slice(Float32).new(n, 0.0_f32)
g = Slice(Float32).new(n, 0.0_f32)
n.times { |i| x[i] = ((i % 401) - 200).to_f32 * 0.02_f32 }
total = 0.0_f64
10.times do
  n.times { |i| r[i] = x[i] > 0.0_f32 ? x[i] : 0.0_f32 }
  n.times { |i| s[i] = 1.0_f32 / (1.0_f32 + Math.exp(-x[i])) }
  n.times { |i| si[i] = x[i] / (1.0_f32 + Math.exp(-x[i])) }
  n.times do |i|
    v = x[i]
    g[i] = 0.5_f32 * v * (1.0_f32 + Math.tanh(0.7978845608_f32 * (v + 0.044715_f32 * v * v * v)))
  end
  sr = 0.0_f64; ss = 0.0_f64; ssi = 0.0_f64; sg = 0.0_f64
  n.times { |i| sr += r[i]; ss += s[i]; ssi += si[i]; sg += g[i] }
  total += sr + ss + ssi + sg
end
puts (total / 2000.0 + 0.5).floor.to_i64
