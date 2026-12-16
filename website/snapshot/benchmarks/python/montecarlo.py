seed = 123456789
inside = 0
for _ in range(10_000_000):
    seed = (seed * 48271) % 2147483647
    x = seed / 2147483647.0
    seed = (seed * 48271) % 2147483647
    y = seed / 2147483647.0
    if x * x + y * y <= 1.0:
        inside += 1
print(inside)
