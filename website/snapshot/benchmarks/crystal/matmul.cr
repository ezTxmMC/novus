n = 200
a = Array(Float64).new(n * n, 0.0)
b = Array(Float64).new(n * n, 0.0)
n.times do |i|
  n.times do |j|
    a[i * n + j] = ((i * 3 + j * 7) % 100) / 100.0
    b[i * n + j] = ((i * 5 + j * 11) % 100) / 100.0
  end
end
total = 0.0
n.times do |i|
  row = i * n
  n.times do |j|
    sum = 0.0
    k = 0
    while k < n
      sum += a[row + k] * b[k * n + j]
      k += 1
    end
    total += sum
  end
end
puts total.round.to_i64
