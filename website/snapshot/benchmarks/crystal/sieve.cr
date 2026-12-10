limit = 2_000_000
flags = Slice(UInt8).new(limit + 1, 1_u8)
p = 2
while p * p <= limit
  if flags[p] == 1_u8
    m = p * p
    while m <= limit
      flags[m] = 0_u8
      m += p
    end
  end
  p += 1
end
count = 0
k = 2
while k <= limit
  count += 1 if flags[k] == 1_u8
  k += 1
end
puts count
