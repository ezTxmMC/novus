package main

import (
	"crypto/sha256"
	"encoding/hex"
	"fmt"
	"strconv"
)

func main() {
	zeros := 0
	last := ""
	for i := 0; i < 50000; i++ {
		sum := sha256.Sum256([]byte("novus-bench-message-" + strconv.Itoa(i)))
		last = hex.EncodeToString(sum[:])
		if last[0] == '0' {
			zeros++
		}
	}
	fmt.Printf("%d %s\n", zeros, last[:16])
}
