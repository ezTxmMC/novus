package main

import (
	"fmt"
	"sync"
)

func worker(start, count int64) int64 {
	var acc int64
	stop := start + count
	for i := start; i < stop; i++ {
		acc += (i*31 + 7) % 997
	}
	return acc
}

func main() {
	const chunk int64 = 25000000
	var results [4]int64
	var wg sync.WaitGroup
	wg.Add(4)
	for w := int64(0); w < 4; w++ {
		go func(idx int64) {
			defer wg.Done()
			results[idx] = worker(idx*chunk, chunk)
		}(w)
	}
	wg.Wait()
	fmt.Println(results[0] + results[1] + results[2] + results[3])
}
