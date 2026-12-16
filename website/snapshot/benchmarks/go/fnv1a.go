package main

import (
	"fmt"
	"hash/fnv"
	"strconv"
)

func main() {
	var acc uint64
	h := fnv.New64a()
	for i := 0; i < 500000; i++ {
		h.Reset()
		h.Write([]byte("user:session:key:" + strconv.Itoa(i)))
		v := h.Sum64() >> 2
		acc = (acc + (v & 0xFFFFFFFF)) % 1000000007
	}
	fmt.Println(acc)
}
