package main

import (
	"fmt"
	"strconv"
	"strings"
)

func escapeInto(b *strings.Builder, s string) {
	for i := 0; i < len(s); i++ {
		switch s[i] {
		case '&':
			b.WriteString("&amp;")
		case '<':
			b.WriteString("&lt;")
		case '>':
			b.WriteString("&gt;")
		case '"':
			b.WriteString("&quot;")
		case '\'':
			b.WriteString("&#39;")
		default:
			b.WriteByte(s[i])
		}
	}
}

func main() {
	var b strings.Builder
	b.Grow(50000 * 80)
	for i := 0; i < 50000; i++ {
		id := strconv.Itoa(i)
		var title string
		if i%4 == 0 {
			title = "Item #" + id + " <tag & \"quote\" 'single'>"
		} else {
			title = "Item #" + id + " plain text"
		}
		b.WriteString("<article data-id=\"")
		b.WriteString(id)
		b.WriteString("\"><h2>")
		escapeInto(&b, title)
		b.WriteString("</h2></article>")
	}
	fmt.Println(b.Len())
}
