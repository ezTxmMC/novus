def fnv1a(s : String) : UInt64
  h = 14695981039346656037_u64
  s.each_byte do |b|
    h ^= b.to_u64
    h = h &* 1099511628211_u64
  end
  h >> 2
end

acc = 0_u64
500_000.times do |i|
  h = fnv1a("user:session:key:#{i}")
  acc = (acc + (h & 0xFFFFFFFF_u64)) % 1_000_000_007_u64
end
puts acc
