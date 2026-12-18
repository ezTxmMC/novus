package main

import (
	"fmt"
	"math"
)

func main() {
	const n = 512
	a := make([]float32, n*n)
	b := make([]float32, n*n)
	c := make([]float32, n*n)
	for i := 0; i < n; i++ {
		for j := 0; j < n; j++ {
			a[i*n+j] = float32((i*7+j*13)%97-48) * 0.01
			b[i*n+j] = float32((i*11+j*3)%89-44) * 0.01
		}
	}
	for i := 0; i < n; i++ {
		row := i * n
		for k := 0; k < n; k++ {
			av := a[row+k]
			brow := k * n
			for j := 0; j < n; j++ {
				c[row+j] += av * b[brow+j]
			}
		}
	}
	var sum float64
	for _, v := range c {
		sum += float64(v)
	}
	fmt.Println(int64(math.Floor(sum + 0.5)))
}
