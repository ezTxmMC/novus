seed = 123456789_i64
inside = 0_i64
i = 0
while i < 10_000_000
  seed = (seed * 48271) % 2147483647
  x = seed / 2147483647.0
  seed = (seed * 48271) % 2147483647
  y = seed / 2147483647.0
  if x * x + y * y <= 1.0
    inside += 1
  end
  i += 1
end
puts inside
