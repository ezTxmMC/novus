MASK64 = 0xFFFFFFFFFFFFFFFF
OFFSET = 14695981039346656037
PRIME = 1099511628211

def fnv1a(data):
    h = OFFSET
    for b in data:
        h = ((h ^ b) * PRIME) & MASK64
    return (h >> 2) & 0xFFFFFFFF

acc = 0
for i in range(500_000):
    acc = (acc + fnv1a(f"user:session:key:{i}".encode("utf-8"))) % 1_000_000_007
print(acc)
