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
	b.Grow(3500000)
	b.WriteString("<!doctype html><html><head><title>Dashboard</title></head><body><table><tbody>")
	active := 0
	for i := 0; i < 25000; i++ {
		isOn := i%3 != 0
		badge := "idle"
		cls := "row idle"
		if isOn {
			active++
			badge = "online"
			cls = "row active"
		}
		id := strconv.Itoa(i)
		var name string
		if i%5 == 0 {
			name = "Node #" + id + " <prod & \"eu\">"
		} else {
			name = "Node #" + id + " worker"
		}
		score := (i*17 + 23) % 1000
		b.WriteString("<tr class=\"")
		b.WriteString(cls)
		b.WriteString("\" data-id=\"")
		b.WriteString(id)
		b.WriteString("\"><td>")
		escapeInto(&b, name)
		b.WriteString("</td><td><span class=\"badge\">")
		b.WriteString(badge)
		b.WriteString("</span></td><td>")
		b.WriteString(strconv.Itoa(score))
		b.WriteString("</td></tr>")
	}
	b.WriteString("</tbody><tfoot><tr><td colspan=\"3\">Active: ")
	b.WriteString(strconv.Itoa(active))
	b.WriteString("</td></tr></tfoot></table></body></html>")
	fmt.Printf("%d %d\n", b.Len(), active)
}
