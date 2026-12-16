package main

import "fmt"

func main() {
	const n = 150000
	dist := make([]int, n)
	for i := range dist {
		dist[i] = -1
	}
	queue := make([]int, n)
	dist[0] = 0
	queue[0] = 0
	head, tail := 0, 1
	for head < tail {
		u := queue[head]
		head++
		d := dist[u] + 1
		v1 := (u*7 + 1) % n
		if dist[v1] == -1 {
			dist[v1] = d
			queue[tail] = v1
			tail++
		}
		v2 := (u*13 + 3) % n
		if dist[v2] == -1 {
			dist[v2] = d
			queue[tail] = v2
			tail++
		}
		v3 := (u*29 + 5) % n
		if dist[v3] == -1 {
			dist[v3] = d
			queue[tail] = v3
			tail++
		}
	}
	var total int64
	for _, d := range dist {
		if d >= 0 {
			total += int64(d)
		}
	}
	fmt.Printf("%d %d\n", tail, total)
}
