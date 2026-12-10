package main

import (
	"encoding/json"
	"fmt"
	"strconv"
)

type Record struct {
	ID     int    `json:"id"`
	Name   string `json:"name"`
	Score  int    `json:"score"`
	Active bool   `json:"active"`
}

func main() {
	items := make([]Record, 20000)
	for i := 0; i < 20000; i++ {
		items[i] = Record{
			ID:     i,
			Name:   "user_" + strconv.Itoa(i%100),
			Score:  (i * 17) % 1000,
			Active: i%2 == 0,
		}
	}
	data, _ := json.Marshal(items)
	var parsed []Record
	_ = json.Unmarshal(data, &parsed)
	sum := 0
	for _, r := range parsed {
		if r.Active {
			sum += r.Score
		}
	}
	fmt.Printf("%d %d\n", len(parsed), sum)
}
