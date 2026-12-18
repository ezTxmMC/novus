import math

def main():
    n = 512
    a = [(((i * 7 + j * 13) % 97) - 48) * 0.01 for i in range(n) for j in range(n)]
    b = [(((i * 11 + j * 3) % 89) - 44) * 0.01 for i in range(n) for j in range(n)]
    bt = [[b[k * n + j] for k in range(n)] for j in range(n)]
    total = 0.0
    for i in range(n):
        ar = a[i * n:(i + 1) * n]
        for j in range(n):
            col = bt[j]
            total += sum(x * y for x, y in zip(ar, col))
    print(math.floor(total + 0.5))

main()
