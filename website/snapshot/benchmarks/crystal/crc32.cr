require "digest/crc32"

base = "novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef"
acc = 0_u64
100_000.times do |i|
  msg = "#{base}-#{i}"
  acc = (acc + Digest::CRC32.checksum(msg).to_u64) % 1_000_000_007_u64
end
puts acc
