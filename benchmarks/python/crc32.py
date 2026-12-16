import zlib

base = "novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef"
acc = 0
for i in range(100_000):
    acc = (acc + (zlib.crc32(f"{base}-{i}".encode("utf-8")) & 0xFFFFFFFF)) % 1_000_000_007
print(acc)
