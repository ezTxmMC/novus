package main

import (
	"fmt"
	"math"
)

func main() {
	const rows, cols = 512, 1024
	x := make([]float32, rows*cols)
	y := make([]float32, rows*cols)
	for r := 0; r < rows; r++ {
		for c := 0; c < cols; c++ {
			x[r*cols+c] = float32((r*17+c*31)%251-125) * 0.03
		}
	}
	var total float64
	for rep := 0; rep < 15; rep++ {
		var sumAll float64
		for r := 0; r < rows; r++ {
			off := r * cols
			mx := x[off]
			for c := 1; c < cols; c++ {
				if x[off+c] > mx {
					mx = x[off+c]
				}
			}
			var s float32
			for c := 0; c < cols; c++ {
				e := float32(math.Exp(float64(x[off+c] - mx)))
				y[off+c] = e
				s += e
			}
			inv := float32(1.0) / s
			for c := 0; c < cols; c++ {
				y[off+c] *= inv
				sumAll += float64(y[off+c])
			}
		}
		total += sumAll + float64(y[0])*1000.0 + float64(y[(rows-1)*cols+(cols-1)])*1000.0
	}
	fmt.Println(int64(math.Floor(total + 0.5)))
}
