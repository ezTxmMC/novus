import hashlib

zeros = 0
last = ""
for i in range(50000):
    last = hashlib.sha256(f"novus-bench-message-{i}".encode()).hexdigest()
    if last[0] == "0":
        zeros += 1
print(f"{zeros} {last[:16]}")
