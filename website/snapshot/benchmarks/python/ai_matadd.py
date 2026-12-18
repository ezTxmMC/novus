import math

def main():
    n = 512 * 1024
    a = [(((i * 3) % 101) - 50) * 0.01 for i in range(n)]
    b = [(((i * 7) % 97) - 48) * 0.01 for i in range(n)]
    c = [(((i * 11) % 89) - 44) * 0.01 for i in range(n)]
    for _ in range(40):
        a = [(av + bv) * 0.95 + 0.25 * cv for av, bv, cv in zip(a, b, c)]
    print(math.floor(sum(a) / 10.0 + 0.5))

main()
