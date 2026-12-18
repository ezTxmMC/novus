import math

def main():
    n = 512 * 1024
    x = [((i % 401) - 200) * 0.02 for i in range(n)]
    exp = math.exp
    tanh = math.tanh
    total = 0.0
    for _ in range(10):
        sr = sum(v for v in x if v > 0.0)
        ss = sum(1.0 / (1.0 + exp(-v)) for v in x)
        ssi = sum(v / (1.0 + exp(-v)) for v in x)
        sg = sum(0.5 * v * (1.0 + tanh(0.7978845608 * (v + 0.044715 * v * v * v))) for v in x)
        total += sr + ss + ssi + sg
    print(math.floor(total / 2000.0 + 0.5))

main()
