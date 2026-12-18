n = 512
a = Slice(Float32).new(n * n, 0.0_f32)
b = Slice(Float32).new(n * n, 0.0_f32)
c = Slice(Float32).new(n * n, 0.0_f32)
n.times do |i|
  n.times do |j|
    a[i * n + j] = (((i * 7 + j * 13) % 97) - 48).to_f32 * 0.01_f32
    b[i * n + j] = (((i * 11 + j * 3) % 89) - 44).to_f32 * 0.01_f32
  end
end
n.times do |i|
  row = i * n
  n.times do |k|
    av = a[row + k]
    brow = k * n
    n.times do |j|
      c[row + j] += av * b[brow + j]
    end
  end
end
sum = 0.0_f64
c.each { |v| sum += v.to_f64 }
puts (sum + 0.5).floor.to_i64
