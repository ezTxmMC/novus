#include <iostream>
#include <memory>

struct Node {
    std::unique_ptr<Node> left;
    std::unique_ptr<Node> right;
};

static std::unique_ptr<Node> make_tree(int depth) {
    auto n = std::make_unique<Node>();
    if (depth > 0) {
        n->left = make_tree(depth - 1);
        n->right = make_tree(depth - 1);
    }
    return n;
}

static long long check_tree(const Node *n) {
    if (!n->left) return 1;
    return 1 + check_tree(n->left.get()) + check_tree(n->right.get());
}

int main() {
    const int maxDepth = 15;
    long long total = check_tree(make_tree(maxDepth + 1).get());
    auto longLived = make_tree(maxDepth);
    for (int depth = 4; depth <= maxDepth; depth += 2) {
        int iterations = 1 << (maxDepth - depth + 4);
        long long check = 0;
        for (int i = 0; i < iterations; i++) check += check_tree(make_tree(depth).get());
        total += check;
    }
    total += check_tree(longLived.get());
    std::cout << total << "\n";
    return 0;
}
