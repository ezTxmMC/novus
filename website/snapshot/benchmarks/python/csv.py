doc = "\n".join(f"dept_{i % 20},{(i * 37) % 500},{i % 5}" for i in range(100000))
totals = {}
grand = 0
for line in doc.split("\n"):
    dept, a, b = line.split(",")
    val = int(a) * (int(b) + 1)
    totals[dept] = totals.get(dept, 0) + val
    grand += val
print(f"{len(totals)} {totals['dept_0']} {grand}")
