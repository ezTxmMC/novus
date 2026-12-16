block = (
    'let value_0 = (alpha + 12345) * 67 - "hello world";\n'
    'if (count >= 42 && ready != false) { total = total + 1; }\n'
    'return compute(item_9, "text_literal", 98765);\n'
    '// comment line with words 12345\n'
)
src = (block * 25_000).encode("utf-8")
n = len(src)
i = 0
ids = nums = strs = ops = 0
while i < n:
    c = src[i]
    if c == 32 or c == 9 or c == 10 or c == 13:
        i += 1
    elif c == 47 and i + 1 < n and src[i + 1] == 47:
        i += 2
        while i < n and src[i] != 10:
            i += 1
    elif c == 34:
        i += 1
        while i < n and src[i] != 34:
            i += 1
        if i < n:
            i += 1
        strs += 1
    elif 48 <= c <= 57:
        i += 1
        while i < n and 48 <= src[i] <= 57:
            i += 1
        nums += 1
    elif (65 <= c <= 90) or (97 <= c <= 122) or c == 95:
        i += 1
        while i < n:
            d = src[i]
            if (65 <= d <= 90) or (97 <= d <= 122) or (48 <= d <= 57) or d == 95:
                i += 1
            else:
                break
        ids += 1
    else:
        ops += 1
        i += 1
print(f"{ids} {nums} {strs} {ops}")
