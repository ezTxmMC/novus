package main

import (
	"fmt"
	"math"
)

func main() {
	const n = 512 * 1024
	x := make([]float32, n)
	r := make([]float32, n)
	s := make([]float32, n)
	si := make([]float32, n)
	g := make([]float32, n)
	for i := 0; i < n; i++ {
		x[i] = float32(i%401-200) * 0.02
	}
	var total float64
	for rep := 0; rep < 10; rep++ {
		for i := 0; i < n; i++ {
			if x[i] > 0 {
				r[i] = x[i]
			} else {
				r[i] = 0
			}
		}
		for i := 0; i < n; i++ {
			s[i] = float32(1.0 / (1.0 + math.Exp(float64(-x[i]))))
		}
		for i := 0; i < n; i++ {
			si[i] = float32(float64(x[i]) / (1.0 + math.Exp(float64(-x[i]))))
		}
		for i := 0; i < n; i++ {
			v := float64(x[i])
			g[i] = float32(0.5 * v * (1.0 + math.Tanh(0.7978845608*(v+0.044715*v*v*v))))
		}
		var sr, ss, ssi, sg float64
		for i := 0; i < n; i++ {
			sr += float64(r[i])
			ss += float64(s[i])
			ssi += float64(si[i])
			sg += float64(g[i])
		}
		total += sr + ss + ssi + sg
	}
	fmt.Println(int64(math.Floor(total/2000.0 + 0.5)))
}
