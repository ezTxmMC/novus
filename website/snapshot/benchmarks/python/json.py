import sys
sys.path.pop(0)
import json

items = [
    {"id": i, "name": f"user_{i % 100}", "score": (i * 17) % 1000, "active": i % 2 == 0}
    for i in range(20000)
]
text = json.dumps(items)
parsed = json.loads(text)
total = sum(item["score"] for item in parsed if item["active"])
print(f"{len(parsed)} {total}")
