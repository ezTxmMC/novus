package main

import (
	"fmt"
	"strconv"
	"strings"
)

func main() {
	var b strings.Builder
	b.Grow(100000 * 16)
	for i := 0; i < 100000; i++ {
		if i > 0 {
			b.WriteByte('\n')
		}
		b.WriteString("dept_")
		b.WriteString(strconv.Itoa(i % 20))
		b.WriteByte(',')
		b.WriteString(strconv.Itoa((i * 37) % 500))
		b.WriteByte(',')
		b.WriteString(strconv.Itoa(i % 5))
	}
	doc := b.String()
	totals := make(map[string]int64, 32)
	var grand int64
	for _, line := range strings.Split(doc, "\n") {
		cols := strings.Split(line, ",")
		a, _ := strconv.ParseInt(cols[1], 10, 64)
		c, _ := strconv.ParseInt(cols[2], 10, 64)
		val := a * (c + 1)
		totals[cols[0]] += val
		grand += val
	}
	fmt.Printf("%d %d %d\n", len(totals), totals["dept_0"], grand)
}
