n = 150_000
dist = Array(Int32).new(n, -1)
queue = Array(Int32).new(n, 0)
dist[0] = 0
queue[0] = 0
head = 0
tail = 1
while head < tail
  u = queue[head]
  head += 1
  d = dist[u] + 1
  v1 = ((u.to_i64 * 7 + 1) % n).to_i32
  if dist[v1] == -1
    dist[v1] = d
    queue[tail] = v1
    tail += 1
  end
  v2 = ((u.to_i64 * 13 + 3) % n).to_i32
  if dist[v2] == -1
    dist[v2] = d
    queue[tail] = v2
    tail += 1
  end
  v3 = ((u.to_i64 * 29 + 5) % n).to_i32
  if dist[v3] == -1
    dist[v3] = d
    queue[tail] = v3
    tail += 1
  end
end
total = 0_i64
dist.each do |d|
  total += d if d >= 0
end
puts "#{tail} #{total}"
