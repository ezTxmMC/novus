import sys
sys.path.pop(0)
import html

parts = ["<!doctype html><html><head><title>Dashboard</title></head><body><table><tbody>"]
active = 0
for i in range(25_000):
    is_on = (i % 3 != 0)
    if is_on:
        active += 1
        badge = "online"
        cls = "row active"
    else:
        badge = "idle"
        cls = "row idle"
    name = f'Node #{i} <prod & "eu">' if i % 5 == 0 else f"Node #{i} worker"
    score = (i * 17 + 23) % 1000
    escaped = html.escape(name, quote=True).replace("&#x27;", "&#39;")
    parts.append(
        f'<tr class="{cls}" data-id="{i}"><td>{escaped}</td>'
        f'<td><span class="badge">{badge}</span></td><td>{score}</td></tr>'
    )
parts.append(f'</tbody><tfoot><tr><td colspan="3">Active: {active}</td></tr></tfoot></table></body></html>')
doc = "".join(parts)
print(f"{len(doc)} {active}")
