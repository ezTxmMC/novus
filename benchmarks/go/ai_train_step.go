package main

import (
	"fmt"
	"math"
)

func matmul(a, b, c []float32, m, n, k int) {
	for i := range c {
		c[i] = 0
	}
	for i := 0; i < m; i++ {
		for kk := 0; kk < k; kk++ {
			av := a[i*k+kk]
			for j := 0; j < n; j++ {
				c[i*n+j] += av * b[kk*n+j]
			}
		}
	}
}

func transpose(a, out []float32, r, c int) {
	for i := 0; i < r; i++ {
		for j := 0; j < c; j++ {
			out[j*r+i] = a[i*c+j]
		}
	}
}

func adamw(p, g, m, v []float32, step int) {
	const lr, b1, b2, eps, wd float32 = 0.05, 0.9, 0.999, 1e-8, 0.01
	bc1 := float32(1.0 - math.Pow(float64(b1), float64(step)))
	bc2 := float32(1.0 - math.Pow(float64(b2), float64(step)))
	for i := range p {
		gi := g[i]
		m[i] = b1*m[i] + (1.0-b1)*gi
		v[i] = b2*v[i] + (1.0-b2)*gi*gi
		p[i] = p[i]*(1.0-lr*wd) - lr*(m[i]/bc1)/(float32(math.Sqrt(float64(v[i]/bc2)))+eps)
	}
}

func main() {
	const B, D, H, C = 64, 128, 256, 32
	x := make([]float32, B*D)
	xT := make([]float32, D*B)
	w1 := make([]float32, D*H)
	w2 := make([]float32, H*C)
	w2T := make([]float32, C*H)
	m1 := make([]float32, D*H)
	v1 := make([]float32, D*H)
	m2 := make([]float32, H*C)
	v2 := make([]float32, H*C)
	hPre := make([]float32, B*H)
	h := make([]float32, B*H)
	hT := make([]float32, H*B)
	logits := make([]float32, B*C)
	dLogits := make([]float32, B*C)
	dW2 := make([]float32, H*C)
	dH := make([]float32, B*H)
	dHPre := make([]float32, B*H)
	dW1 := make([]float32, D*H)
	targets := make([]int, B)

	for i := 0; i < B; i++ {
		targets[i] = (i*5 + 3) % C
		for j := 0; j < D; j++ {
			x[i*D+j] = float32((i*19+j*7)%97-48) * 0.02
		}
	}
	for i := 0; i < D; i++ {
		for j := 0; j < H; j++ {
			w1[i*H+j] = float32((i*11+j*23)%89-44) * 0.015
		}
	}
	for i := 0; i < H; i++ {
		for j := 0; j < C; j++ {
			w2[i*C+j] = float32((i*29+j*13)%83-41) * 0.015
		}
	}
	transpose(x, xT, B, D)

	var firstLoss, lastLoss float64
	invB := float32(1.0) / float32(B)
	for step := 1; step <= 20; step++ {
		matmul(x, w1, hPre, B, H, D)
		for i := range hPre {
			h[i] = float32(float64(hPre[i]) / (1.0 + math.Exp(float64(-hPre[i]))))
		}
		matmul(h, w2, logits, B, C, H)
		var loss float64
		for r := 0; r < B; r++ {
			off := r * C
			mx := logits[off]
			for c := 1; c < C; c++ {
				if logits[off+c] > mx {
					mx = logits[off+c]
				}
			}
			var s float32
			for c := 0; c < C; c++ {
				e := float32(math.Exp(float64(logits[off+c] - mx)))
				dLogits[off+c] = e
				s += e
			}
			inv := float32(1.0) / s
			for c := 0; c < C; c++ {
				dLogits[off+c] *= inv
			}
			pt := dLogits[off+targets[r]]
			if pt < 1e-12 {
				pt = 1e-12
			}
			loss -= math.Log(float64(pt))
			for c := 0; c < C; c++ {
				dLogits[off+c] *= invB
			}
			dLogits[off+targets[r]] -= invB
		}
		loss /= float64(B)
		if step == 1 {
			firstLoss = loss
		}
		lastLoss = loss

		transpose(h, hT, B, H)
		matmul(hT, dLogits, dW2, H, C, B)
		transpose(w2, w2T, H, C)
		matmul(dLogits, w2T, dH, B, H, C)
		for i := range hPre {
			xv := float64(hPre[i])
			sig := 1.0 / (1.0 + math.Exp(-xv))
			dHPre[i] = float32(float64(dH[i]) * sig * (1.0 + xv*(1.0-sig)))
		}
		matmul(xT, dHPre, dW1, D, H, B)
		adamw(w1, dW1, m1, v1, step)
		adamw(w2, dW2, m2, v2, step)
	}
	fmt.Printf("%d %d\n", int64(math.Floor(firstLoss*100.0+0.5)), int64(math.Floor(lastLoss*100.0+0.5)))
}
