package main

import (
	"fmt"
	"math"
)

func main() {
	const rows, cols = 512, 1024
	x := make([]float32, rows*cols)
	w := make([]float32, cols)
	y := make([]float32, rows*cols)
	for r := 0; r < rows; r++ {
		for c := 0; c < cols; c++ {
			x[r*cols+c] = float32((r*13+c*7)%199-99) * 0.02
		}
	}
	for c := 0; c < cols; c++ {
		w[c] = 0.5 + float32(c%50)*0.02
	}
	var total float64
	for rep := 0; rep < 20; rep++ {
		var s float64
		for r := 0; r < rows; r++ {
			off := r * cols
			var ss float32
			for c := 0; c < cols; c++ {
				v := x[off+c]
				ss += v * v
			}
			inv := float32(1.0 / math.Sqrt(float64(ss)/float64(cols)+1e-5))
			for c := 0; c < cols; c++ {
				y[off+c] = x[off+c] * inv * w[c]
				s += float64(y[off+c])
			}
		}
		total += s
	}
	fmt.Println(int64(math.Floor(total/100.0 + 0.5)))
}
