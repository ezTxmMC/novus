package main

import "fmt"

func main() {
	const limit = 2000000
	flags := make([]byte, limit+1)
	for i := range flags {
		flags[i] = 1
	}
	for p := 2; p*p <= limit; p++ {
		if flags[p] == 1 {
			for m := p * p; m <= limit; m += p {
				flags[m] = 0
			}
		}
	}
	count := 0
	for k := 2; k <= limit; k++ {
		if flags[k] == 1 {
			count++
		}
	}
	fmt.Println(count)
}
