import math

def matmul(a, b, m, n, k):
    bt = [[b[kk * n + j] for kk in range(k)] for j in range(n)]
    out = [0.0] * (m * n)
    for i in range(m):
        ar = a[i * k:(i + 1) * k]
        off = i * n
        for j in range(n):
            col = bt[j]
            out[off + j] = sum(x * y for x, y in zip(ar, col))
    return out

def transpose(a, r, c):
    return [a[i * c + j] for j in range(c) for i in range(r)]

def adamw(p, g, m, v, step):
    lr, b1, b2, eps, wd = 0.05, 0.9, 0.999, 1e-8, 0.01
    bc1 = 1.0 - (b1 ** step)
    bc2 = 1.0 - (b2 ** step)
    sqrt = math.sqrt
    decay = 1.0 - lr * wd
    for i in range(len(p)):
        gi = g[i]
        mi = b1 * m[i] + (1.0 - b1) * gi
        vi = b2 * v[i] + (1.0 - b2) * gi * gi
        m[i] = mi
        v[i] = vi
        p[i] = p[i] * decay - lr * (mi / bc1) / (sqrt(vi / bc2) + eps)

def main():
    B, D, H, C = 64, 128, 256, 32
    x = [(((i * 19 + j * 7) % 97) - 48) * 0.02 for i in range(B) for j in range(D)]
    targets = [(i * 5 + 3) % C for i in range(B)]
    w1 = [(((i * 11 + j * 23) % 89) - 44) * 0.015 for i in range(D) for j in range(H)]
    w2 = [(((i * 29 + j * 13) % 83) - 41) * 0.015 for i in range(H) for j in range(C)]
    m1 = [0.0] * (D * H); v1 = [0.0] * (D * H)
    m2 = [0.0] * (H * C); v2 = [0.0] * (H * C)
    xT = transpose(x, B, D)
    exp = math.exp
    log = math.log
    invB = 1.0 / B
    first_loss = 0.0
    last_loss = 0.0

    for step in range(1, 21):
        h_pre = matmul(x, w1, B, H, D)
        hv = [v / (1.0 + exp(-v)) for v in h_pre]
        logits = matmul(hv, w2, B, C, H)
        d_logits = [0.0] * (B * C)
        loss = 0.0
        for r in range(B):
            off = r * C
            row = logits[off:off + C]
            mx = max(row)
            exps = [exp(v - mx) for v in row]
            inv = 1.0 / sum(exps)
            probs = [v * inv for v in exps]
            pt = probs[targets[r]]
            loss -= log(pt if pt > 1e-12 else 1e-12)
            for c in range(C):
                d_logits[off + c] = probs[c] * invB
            d_logits[off + targets[r]] -= invB
        loss /= B
        if step == 1:
            first_loss = loss
        last_loss = loss

        hT = transpose(hv, B, H)
        dW2 = matmul(hT, d_logits, H, C, B)
        w2T = transpose(w2, H, C)
        dH = matmul(d_logits, w2T, B, H, C)
        dH_pre = []
        for xv, dhv in zip(h_pre, dH):
            sig = 1.0 / (1.0 + exp(-xv))
            dH_pre.append(dhv * sig * (1.0 + xv * (1.0 - sig)))
        dW1 = matmul(xT, dH_pre, D, H, B)
        adamw(w1, dW1, m1, v1, step)
        adamw(w2, dW2, m2, v2, step)

    print(f"{math.floor(first_loss * 100.0 + 0.5)} {math.floor(last_loss * 100.0 + 0.5)}")

main()
