import math

def main():
    rows, cols = 512, 1024
    x = [[(((r * 17 + c * 31) % 251) - 125) * 0.03 for c in range(cols)] for r in range(rows)]
    exp = math.exp
    total = 0.0
    for _ in range(15):
        sum_all = 0.0
        first_val = 0.0
        last_val = 0.0
        for r in range(rows):
            xr = x[r]
            mx = max(xr)
            exps = [exp(v - mx) for v in xr]
            inv = 1.0 / sum(exps)
            yr = [v * inv for v in exps]
            sum_all += sum(yr)
            if r == 0:
                first_val = yr[0]
            if r == rows - 1:
                last_val = yr[cols - 1]
        total += sum_all + first_val * 1000.0 + last_val * 1000.0
    print(math.floor(total + 0.5))

main()
