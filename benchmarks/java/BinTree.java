public class BinTree {
    static class Node {
        final Node left, right;
        Node(Node l, Node r) { this.left = l; this.right = r; }
    }

    static Node makeTree(int depth) {
        if (depth == 0) return new Node(null, null);
        return new Node(makeTree(depth - 1), makeTree(depth - 1));
    }

    static long checkTree(Node n) {
        if (n.left == null) return 1;
        return 1 + checkTree(n.left) + checkTree(n.right);
    }

    public static void main(String[] args) {
        int maxDepth = 15;
        long total = checkTree(makeTree(maxDepth + 1));
        Node longLived = makeTree(maxDepth);
        for (int depth = 4; depth <= maxDepth; depth += 2) {
            int iterations = 1 << (maxDepth - depth + 4);
            long check = 0;
            for (int i = 0; i < iterations; i++) check += checkTree(makeTree(depth));
            total += check;
        }
        total += checkTree(longLived);
        System.out.println(total);
    }
}
