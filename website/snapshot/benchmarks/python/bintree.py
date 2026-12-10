def make_tree(depth):
    if depth == 0:
        return (None, None)
    return (make_tree(depth - 1), make_tree(depth - 1))

def check_tree(n):
    if n[0] is None:
        return 1
    return 1 + check_tree(n[0]) + check_tree(n[1])

max_depth = 15
total = check_tree(make_tree(max_depth + 1))
long_lived = make_tree(max_depth)
for depth in range(4, max_depth + 1, 2):
    iterations = 1 << (max_depth - depth + 4)
    check = 0
    for _ in range(iterations):
        check += check_tree(make_tree(depth))
    total += check
total += check_tree(long_lived)
print(total)
