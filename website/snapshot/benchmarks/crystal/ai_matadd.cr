n = 512 * 1024
a = Slice(Float32).new(n, 0.0_f32)
b = Slice(Float32).new(n, 0.0_f32)
c = Slice(Float32).new(n, 0.0_f32)
n.times do |i|
  a[i] = (((i * 3) % 101) - 50).to_f32 * 0.01_f32
  b[i] = (((i * 7) % 97) - 48).to_f32 * 0.01_f32
  c[i] = (((i * 11) % 89) - 44).to_f32 * 0.01_f32
end
40.times do
  n.times { |i| a[i] += b[i] }
  n.times { |i| a[i] *= 0.95_f32 }
  n.times { |i| a[i] += 0.25_f32 * c[i] }
end
sum = 0.0_f64
a.each { |v| sum += v.to_f64 }
puts (sum / 10.0 + 0.5).floor.to_i64
