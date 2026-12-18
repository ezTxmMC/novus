import math

def main():
    rows, cols = 512, 1024
    x = [[(((r * 13 + c * 7) % 199) - 99) * 0.02 for c in range(cols)] for r in range(rows)]
    w = [0.5 + (c % 50) * 0.02 for c in range(cols)]
    sqrt = math.sqrt
    total = 0.0
    for _ in range(20):
        s = 0.0
        for xr in x:
            ss = sum(v * v for v in xr)
            inv = 1.0 / sqrt(ss / cols + 1e-5)
            s += sum(v * inv * wv for v, wv in zip(xr, w))
        total += s
    print(math.floor(total / 100.0 + 0.5))

main()
