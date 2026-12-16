package main

import (
	"fmt"
	"hash/crc32"
	"strconv"
)

func main() {
	base := "novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef-novus-benchmark-payload-0123456789abcdef"
	var acc uint64
	for i := 0; i < 100000; i++ {
		msg := base + "-" + strconv.Itoa(i)
		acc = (acc + uint64(crc32.ChecksumIEEE([]byte(msg)))) % 1000000007
	}
	fmt.Println(acc)
}
