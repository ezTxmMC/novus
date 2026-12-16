package main

import (
	"fmt"
	"strings"
)

func main() {
	block := "let value_0 = (alpha + 12345) * 67 - \"hello world\";\n" +
		"if (count >= 42 && ready != false) { total = total + 1; }\n" +
		"return compute(item_9, \"text_literal\", 98765);\n" +
		"// comment line with words 12345\n"
	src := strings.Repeat(block, 25000)
	n := len(src)
	i := 0
	var ids, nums, strs, ops int64
	for i < n {
		c := src[i]
		if c == ' ' || c == '\t' || c == '\n' || c == '\r' {
			i++
		} else if c == '/' && i+1 < n && src[i+1] == '/' {
			i += 2
			for i < n && src[i] != '\n' {
				i++
			}
		} else if c == '"' {
			i++
			for i < n && src[i] != '"' {
				i++
			}
			if i < n {
				i++
			}
			strs++
		} else if c >= '0' && c <= '9' {
			i++
			for i < n && src[i] >= '0' && src[i] <= '9' {
				i++
			}
			nums++
		} else if (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' {
			i++
			for i < n {
				d := src[i]
				if (d >= 'A' && d <= 'Z') || (d >= 'a' && d <= 'z') || (d >= '0' && d <= '9') || d == '_' {
					i++
				} else {
					break
				}
			}
			ids++
		} else {
			ops++
			i++
		}
	}
	fmt.Printf("%d %d %d %d\n", ids, nums, strs, ops)
}
