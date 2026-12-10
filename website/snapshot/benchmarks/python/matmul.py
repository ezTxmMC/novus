n = 200
a = [((i * 3 + j * 7) % 100) / 100.0 for i in range(n) for j in range(n)]
b = [((i * 5 + j * 11) % 100) / 100.0 for i in range(n) for j in range(n)]
total = 0.0
for i in range(n):
    row = a[i * n : (i + 1) * n]
    for j in range(n):
        s = 0.0
        for k in range(n):
            s += row[k] * b[k * n + j]
        total += s
print(round(total))
