package main

import (
	"fmt"
	"math"
)

func main() {
	const n = 200
	a := make([]float64, n*n)
	b := make([]float64, n*n)
	for i := 0; i < n; i++ {
		for j := 0; j < n; j++ {
			a[i*n+j] = float64((i*3+j*7)%100) / 100.0
			b[i*n+j] = float64((i*5+j*11)%100) / 100.0
		}
	}
	total := 0.0
	for i := 0; i < n; i++ {
		row := i * n
		for j := 0; j < n; j++ {
			sum := 0.0
			for k := 0; k < n; k++ {
				sum += a[row+k] * b[k*n+j]
			}
			total += sum
		}
	}
	fmt.Println(int64(math.Round(total)))
}
