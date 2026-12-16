package main

import "fmt"

func main() {
	var seed int64 = 123456789
	var inside int64 = 0
	for i := 0; i < 10000000; i++ {
		seed = (seed * 48271) % 2147483647
		x := float64(seed) / 2147483647.0
		seed = (seed * 48271) % 2147483647
		y := float64(seed) / 2147483647.0
		if x*x+y*y <= 1.0 {
			inside++
		}
	}
	fmt.Println(inside)
}
