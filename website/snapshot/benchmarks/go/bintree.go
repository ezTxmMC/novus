package main

import "fmt"

type Node struct {
	left, right *Node
}

func makeTree(depth int) *Node {
	if depth == 0 {
		return &Node{}
	}
	return &Node{makeTree(depth - 1), makeTree(depth - 1)}
}

func checkTree(n *Node) int64 {
	if n.left == nil {
		return 1
	}
	return 1 + checkTree(n.left) + checkTree(n.right)
}

func main() {
	const maxDepth = 15
	total := checkTree(makeTree(maxDepth + 1))
	longLived := makeTree(maxDepth)
	for depth := 4; depth <= maxDepth; depth += 2 {
		iterations := 1 << (maxDepth - depth + 4)
		var check int64
		for i := 0; i < iterations; i++ {
			check += checkTree(makeTree(depth))
		}
		total += check
	}
	total += checkTree(longLived)
	fmt.Println(total)
}
