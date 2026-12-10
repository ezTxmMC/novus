limit = 2000000
flags = bytearray([1]) * (limit + 1)
p = 2
while p * p <= limit:
    if flags[p]:
        flags[p * p : limit + 1 : p] = bytes(len(range(p * p, limit + 1, p)))
    p += 1
print(sum(flags[2:]))
