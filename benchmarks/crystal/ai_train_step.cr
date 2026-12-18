def matmul(a : Slice(Float32), b : Slice(Float32), c : Slice(Float32), m : Int32, n : Int32, k : Int32)
  c.fill(0.0_f32)
  m.times do |i|
    k.times do |kk|
      av = a[i * k + kk]
      n.times { |j| c[i * n + j] += av * b[kk * n + j] }
    end
  end
end

def transpose(a : Slice(Float32), dst : Slice(Float32), r : Int32, c : Int32)
  r.times { |i| c.times { |j| dst[j * r + i] = a[i * c + j] } }
end

def adamw(p : Slice(Float32), g : Slice(Float32), m : Slice(Float32), v : Slice(Float32), step : Int32)
  lr = 0.05_f32; b1 = 0.9_f32; b2 = 0.999_f32; eps = 1e-8_f32; wd = 0.01_f32
  bc1 = (1.0 - b1.to_f64 ** step).to_f32
  bc2 = (1.0 - b2.to_f64 ** step).to_f32
  p.size.times do |i|
    gi = g[i]
    m[i] = b1 * m[i] + (1.0_f32 - b1) * gi
    v[i] = b2 * v[i] + (1.0_f32 - b2) * gi * gi
    p[i] = p[i] * (1.0_f32 - lr * wd) - lr * (m[i] / bc1) / (Math.sqrt(v[i] / bc2) + eps)
  end
end

b = 64; d = 128; h = 256; c = 32
x = Slice(Float32).new(b * d, 0.0_f32); xt = Slice(Float32).new(d * b, 0.0_f32)
w1 = Slice(Float32).new(d * h, 0.0_f32); w2 = Slice(Float32).new(h * c, 0.0_f32); w2t = Slice(Float32).new(c * h, 0.0_f32)
m1 = Slice(Float32).new(d * h, 0.0_f32); v1 = Slice(Float32).new(d * h, 0.0_f32)
m2 = Slice(Float32).new(h * c, 0.0_f32); v2 = Slice(Float32).new(h * c, 0.0_f32)
h_pre = Slice(Float32).new(b * h, 0.0_f32); hv = Slice(Float32).new(b * h, 0.0_f32); ht = Slice(Float32).new(h * b, 0.0_f32)
logits = Slice(Float32).new(b * c, 0.0_f32); d_logits = Slice(Float32).new(b * c, 0.0_f32)
d_w2 = Slice(Float32).new(h * c, 0.0_f32); d_h = Slice(Float32).new(b * h, 0.0_f32)
d_h_pre = Slice(Float32).new(b * h, 0.0_f32); d_w1 = Slice(Float32).new(d * h, 0.0_f32)
targets = Array(Int32).new(b, 0)

b.times do |i|
  targets[i] = (i * 5 + 3) % c
  d.times { |j| x[i * d + j] = (((i * 19 + j * 7) % 97) - 48).to_f32 * 0.02_f32 }
end
d.times { |i| h.times { |j| w1[i * h + j] = (((i * 11 + j * 23) % 89) - 44).to_f32 * 0.015_f32 } }
h.times { |i| c.times { |j| w2[i * c + j] = (((i * 29 + j * 13) % 83) - 41).to_f32 * 0.015_f32 } }
transpose(x, xt, b, d)

first_loss = 0.0_f64; last_loss = 0.0_f64; inv_b = 1.0_f32 / b.to_f32
(1..20).each do |step|
  matmul(x, w1, h_pre, b, h, d)
  (b * h).times { |i| hv[i] = h_pre[i] / (1.0_f32 + Math.exp(-h_pre[i])) }
  matmul(hv, w2, logits, b, c, h)
  loss = 0.0_f64
  b.times do |r|
    off = r * c
    mx = logits[off]
    (1...c).each { |j| v = logits[off + j]; mx = v if v > mx }
    s = 0.0_f32
    c.times { |j| e = Math.exp(logits[off + j] - mx); d_logits[off + j] = e; s += e }
    inv = 1.0_f32 / s
    c.times { |j| d_logits[off + j] *= inv }
    pt = d_logits[off + targets[r]]
    pt = 1e-12_f32 if pt < 1e-12_f32
    loss -= Math.log(pt.to_f64)
    c.times { |j| d_logits[off + j] *= inv_b }
    d_logits[off + targets[r]] -= inv_b
  end
  loss /= b.to_f64
  first_loss = loss if step == 1
  last_loss = loss

  transpose(hv, ht, b, h)
  matmul(ht, d_logits, d_w2, h, c, b)
  transpose(w2, w2t, h, c)
  matmul(d_logits, w2t, d_h, b, h, c)
  (b * h).times do |i|
    xv = h_pre[i]; sig = 1.0_f32 / (1.0_f32 + Math.exp(-xv))
    d_h_pre[i] = d_h[i] * sig * (1.0_f32 + xv * (1.0_f32 - sig))
  end
  matmul(xt, d_h_pre, d_w1, d, h, b)
  adamw(w1, d_w1, m1, v1, step)
  adamw(w2, d_w2, m2, v2, step)
end
puts "#{(first_loss * 100.0 + 0.5).floor.to_i64} #{(last_loss * 100.0 + 0.5).floor.to_i64}"
