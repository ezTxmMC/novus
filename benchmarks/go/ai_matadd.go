package main

import (
	"fmt"
	"math"
)

func main() {
	const n = 512 * 1024
	a := make([]float32, n)
	b := make([]float32, n)
	c := make([]float32, n)
	for i := 0; i < n; i++ {
		a[i] = float32((i*3)%101-50) * 0.01
		b[i] = float32((i*7)%97-48) * 0.01
		c[i] = float32((i*11)%89-44) * 0.01
	}
	for rep := 0; rep < 40; rep++ {
		for i := 0; i < n; i++ {
			a[i] += b[i]
		}
		for i := 0; i < n; i++ {
			a[i] *= 0.95
		}
		for i := 0; i < n; i++ {
			a[i] += 0.25 * c[i]
		}
	}
	var sum float64
	for _, v := range a {
		sum += float64(v)
	}
	fmt.Println(int64(math.Floor(sum/10.0 + 0.5)))
}
