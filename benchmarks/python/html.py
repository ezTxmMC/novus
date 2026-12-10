import sys
sys.path.pop(0)
import html

parts = []
for i in range(50000):
    if i % 4 == 0:
        title = f"Item #{i} <tag & \"quote\" 'single'>"
    else:
        title = f"Item #{i} plain text"
    escaped = html.escape(title, quote=True).replace("&#x27;", "&#39;")
    parts.append(f'<article data-id="{i}"><h2>{escaped}</h2></article>')
doc = "".join(parts)
print(len(doc))
