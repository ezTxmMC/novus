/* nv_crypto.h - SHA-1, MD5, AES-128-CFB8 and random bytes. Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_CRYPTO_H
#define NV_CRYPTO_H

/* ------------------------------------------------------------------ */
/* Crypto: SHA-1, MD5, AES-128-CFB8, random bytes                      */
/* ------------------------------------------------------------------ */

/* Only what a Minecraft style handshake needs: SHA-1 for the session server
 * digest, MD5 for offline UUIDs (version 3 of "OfflinePlayer:<name>") and
 * AES-128 in CFB-8 for the encrypted stream. All produce raw bytes. */

/* ---- SHA-1 ---- */

typedef struct {
    unsigned int h[5];
    unsigned char block[64];
    size_t len;
    int fill;
} NvSha1;

static void nv_memzero(void *ptr, size_t len) {
    volatile unsigned char *p = (volatile unsigned char *)ptr;
    while (len--) {
        *p++ = 0;
    }
}

static unsigned int nv_rotl32(unsigned int v, int n) { return (v << n) | (v >> (32 - n)); }

static void nv_sha1_block(NvSha1 *s, const unsigned char *p) {
    unsigned int w[80];
    unsigned int a, b, c, d, e;
    int i;
    for (i = 0; i < 16; i++) {
        w[i] = ((unsigned int)p[i * 4] << 24) | ((unsigned int)p[i * 4 + 1] << 16) |
               ((unsigned int)p[i * 4 + 2] << 8) | (unsigned int)p[i * 4 + 3];
    }
    for (i = 16; i < 80; i++) {
        w[i] = nv_rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }
    a = s->h[0];
    b = s->h[1];
    c = s->h[2];
    d = s->h[3];
    e = s->h[4];
    for (i = 0; i < 80; i++) {
        unsigned int f;
        unsigned int k;
        if (i < 20) {
            f = (b & c) | (~b & d);
            k = 0x5a827999u;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ed9eba1u;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8f1bbcdcu;
        } else {
            f = b ^ c ^ d;
            k = 0xca62c1d6u;
        }
        {
            unsigned int t = nv_rotl32(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = nv_rotl32(b, 30);
            b = a;
            a = t;
        }
    }
    s->h[0] += a;
    s->h[1] += b;
    s->h[2] += c;
    s->h[3] += d;
    s->h[4] += e;
}

static void nv_sha1(const unsigned char *data, size_t len, unsigned char out[20]) {
    NvSha1 s;
    unsigned char tail[128];
    size_t i, rest, total;
    unsigned long long bits = (unsigned long long)len * 8;
    s.h[0] = 0x67452301u;
    s.h[1] = 0xefcdab89u;
    s.h[2] = 0x98badcfeu;
    s.h[3] = 0x10325476u;
    s.h[4] = 0xc3d2e1f0u;
    for (i = 0; i + 64 <= len; i += 64) {
        nv_sha1_block(&s, data + i);
    }
    rest = len - i;
    if (rest > 0) {
        memcpy(tail, data + i, rest);
    }
    tail[rest++] = 0x80;
    total = (rest > 56) ? 128 : 64;
    memset(tail + rest, 0, total - rest);
    for (i = 0; i < 8; i++) {
        tail[total - 1 - i] = (unsigned char)((bits >> (i * 8)) & 0xff);
    }
    nv_sha1_block(&s, tail);
    if (total == 128) {
        nv_sha1_block(&s, tail + 64);
    }
    for (i = 0; i < 5; i++) {
        out[i * 4] = (unsigned char)((s.h[i] >> 24) & 0xff);
        out[i * 4 + 1] = (unsigned char)((s.h[i] >> 16) & 0xff);
        out[i * 4 + 2] = (unsigned char)((s.h[i] >> 8) & 0xff);
        out[i * 4 + 3] = (unsigned char)(s.h[i] & 0xff);
    }
}

/* ---- MD5 ---- */

static const unsigned int nv_md5_k[64] = {
    0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu, 0xf57c0fafu, 0x4787c62au, 0xa8304613u,
    0xfd469501u, 0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu, 0x6b901122u, 0xfd987193u,
    0xa679438eu, 0x49b40821u, 0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau, 0xd62f105du,
    0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u, 0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu,
    0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au, 0xfffa3942u, 0x8771f681u, 0x6d9d6122u,
    0xfde5380cu, 0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u, 0x289b7ec6u, 0xeaa127fau,
    0xd4ef3085u, 0x04881d05u, 0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u, 0xf4292244u,
    0x432aff97u, 0xab9423a7u, 0xfc93a039u, 0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
    0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u, 0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu,
    0xeb86d391u};

static const int nv_md5_r[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                                 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                                 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                                 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};

static void nv_md5_block(unsigned int h[4], const unsigned char *p) {
    unsigned int w[16];
    unsigned int a = h[0];
    unsigned int b = h[1];
    unsigned int c = h[2];
    unsigned int d = h[3];
    int i;
    for (i = 0; i < 16; i++) {
        w[i] = (unsigned int)p[i * 4] | ((unsigned int)p[i * 4 + 1] << 8) |
               ((unsigned int)p[i * 4 + 2] << 16) | ((unsigned int)p[i * 4 + 3] << 24);
    }
    for (i = 0; i < 64; i++) {
        unsigned int f;
        int g;
        if (i < 16) {
            f = (b & c) | (~b & d);
            g = i;
        } else if (i < 32) {
            f = (d & b) | (~d & c);
            g = (5 * i + 1) % 16;
        } else if (i < 48) {
            f = b ^ c ^ d;
            g = (3 * i + 5) % 16;
        } else {
            f = c ^ (b | ~d);
            g = (7 * i) % 16;
        }
        {
            unsigned int t = d;
            unsigned int sum = a + f + nv_md5_k[i] + w[g];
            d = c;
            c = b;
            b = b + nv_rotl32(sum, nv_md5_r[i]);
            a = t;
        }
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
}

static void nv_md5(const unsigned char *data, size_t len, unsigned char out[16]) {
    unsigned int h[4];
    unsigned char tail[128];
    size_t i, rest, total;
    unsigned long long bits = (unsigned long long)len * 8;
    h[0] = 0x67452301u;
    h[1] = 0xefcdab89u;
    h[2] = 0x98badcfeu;
    h[3] = 0x10325476u;
    for (i = 0; i + 64 <= len; i += 64) {
        nv_md5_block(h, data + i);
    }
    rest = len - i;
    if (rest > 0) {
        memcpy(tail, data + i, rest);
    }
    tail[rest++] = 0x80;
    total = (rest > 56) ? 128 : 64;
    memset(tail + rest, 0, total - rest);
    for (i = 0; i < 8; i++) {
        tail[total - 8 + i] = (unsigned char)((bits >> (i * 8)) & 0xff);
    }
    nv_md5_block(h, tail);
    if (total == 128) {
        nv_md5_block(h, tail + 64);
    }
    for (i = 0; i < 4; i++) {
        out[i * 4] = (unsigned char)(h[i] & 0xff);
        out[i * 4 + 1] = (unsigned char)((h[i] >> 8) & 0xff);
        out[i * 4 + 2] = (unsigned char)((h[i] >> 16) & 0xff);
        out[i * 4 + 3] = (unsigned char)((h[i] >> 24) & 0xff);
    }
}

/* ---- AES-128 ---- */

static const unsigned char nv_aes_sbox[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16};

static unsigned char nv_aes_xtime(unsigned char x) {
    return (unsigned char)((x << 1) ^ ((x & 0x80) ? 0x1b : 0x00));
}

/* AES-128: 11 round keys of 16 bytes. */
static void nv_aes_expand(const unsigned char key[16], unsigned char rk[176]) {
    static const unsigned char rcon[10] = {0x01, 0x02, 0x04, 0x08, 0x10,
                                           0x20, 0x40, 0x80, 0x1b, 0x36};
    int i;
    memcpy(rk, key, 16);
    for (i = 4; i < 44; i++) {
        unsigned char t[4];
        memcpy(t, rk + (i - 1) * 4, 4);
        if (i % 4 == 0) {
            unsigned char tmp = t[0];
            t[0] = (unsigned char)(nv_aes_sbox[t[1]] ^ rcon[i / 4 - 1]);
            t[1] = nv_aes_sbox[t[2]];
            t[2] = nv_aes_sbox[t[3]];
            t[3] = nv_aes_sbox[tmp];
        }
        rk[i * 4] = (unsigned char)(rk[(i - 4) * 4] ^ t[0]);
        rk[i * 4 + 1] = (unsigned char)(rk[(i - 4) * 4 + 1] ^ t[1]);
        rk[i * 4 + 2] = (unsigned char)(rk[(i - 4) * 4 + 2] ^ t[2]);
        rk[i * 4 + 3] = (unsigned char)(rk[(i - 4) * 4 + 3] ^ t[3]);
    }
}

/* CFB-8 only ever encrypts blocks, in both directions - no inverse cipher. */
static void nv_aes_encrypt_block(const unsigned char rk[176], const unsigned char in[16],
                                 unsigned char out[16]) {
    unsigned char s[16];
    int round;
    int i;
    for (i = 0; i < 16; i++) {
        s[i] = (unsigned char)(in[i] ^ rk[i]);
    }
    for (round = 1; round <= 10; round++) {
        unsigned char t[16];
        for (i = 0; i < 16; i++) {
            s[i] = nv_aes_sbox[s[i]];
        }
        /* ShiftRows on the column major state */
        t[0] = s[0];   t[4] = s[4];   t[8] = s[8];    t[12] = s[12];
        t[1] = s[5];   t[5] = s[9];   t[9] = s[13];   t[13] = s[1];
        t[2] = s[10];  t[6] = s[14];  t[10] = s[2];   t[14] = s[6];
        t[3] = s[15];  t[7] = s[3];   t[11] = s[7];   t[15] = s[11];
        memcpy(s, t, 16);
        if (round != 10) {
            for (i = 0; i < 16; i += 4) {
                unsigned char a0 = s[i];
                unsigned char a1 = s[i + 1];
                unsigned char a2 = s[i + 2];
                unsigned char a3 = s[i + 3];
                unsigned char all = (unsigned char)(a0 ^ a1 ^ a2 ^ a3);
                s[i] = (unsigned char)(a0 ^ all ^ nv_aes_xtime((unsigned char)(a0 ^ a1)));
                s[i + 1] = (unsigned char)(a1 ^ all ^ nv_aes_xtime((unsigned char)(a1 ^ a2)));
                s[i + 2] = (unsigned char)(a2 ^ all ^ nv_aes_xtime((unsigned char)(a2 ^ a3)));
                s[i + 3] = (unsigned char)(a3 ^ all ^ nv_aes_xtime((unsigned char)(a3 ^ a0)));
            }
        }
        for (i = 0; i < 16; i++) {
            s[i] = (unsigned char)(s[i] ^ rk[round * 16 + i]);
        }
    }
    memcpy(out, s, 16);
}

/* A CFB-8 stream keeps its shift register between calls, so one handle per
 * direction per connection. */
typedef struct {
    unsigned char rk[176];
    unsigned char iv[16];
    int encrypt;
    int used;
} NvCipher;

#define NV_CIPHER_MAX 4096
NV_STATIC_MUTEX(nv_cipher_lock);
static NvCipher nv_ciphers[NV_CIPHER_MAX];
static int nv_cipher_count = 0;

static nv nv_crypto_cipher_new(nv key, nv iv, nv encrypt) {
    int klen;
    int ivlen;
    const char *k = nv_bin(key, &klen);
    const char *v = nv_bin(iv, &ivlen);
    int slot;
    if (klen != 16 || ivlen != 16) {
        return nv_int(-1);
    }
    NV_STATIC_LOCK(nv_cipher_lock);
    for (slot = 0; slot < nv_cipher_count; slot++) {
        if (!nv_ciphers[slot].used) {
            break;
        }
    }
    if (slot == nv_cipher_count) {
        if (nv_cipher_count >= NV_CIPHER_MAX) {
            NV_STATIC_UNLOCK(nv_cipher_lock);
            return nv_int(-1);
        }
        nv_cipher_count++;
    }
    nv_aes_expand((const unsigned char *)k, nv_ciphers[slot].rk);
    memcpy(nv_ciphers[slot].iv, v, 16);
    nv_ciphers[slot].encrypt = nv_truthy(encrypt);
    nv_ciphers[slot].used = 1;
    NV_STATIC_UNLOCK(nv_cipher_lock);
    return nv_int(slot);
}

static nv nv_crypto_cipher_free(nv handle) {
    long long h = nv_as_int(handle);
    NV_STATIC_LOCK(nv_cipher_lock);
    if (h >= 0 && h < nv_cipher_count) {
        nv_memzero(&nv_ciphers[h], sizeof(NvCipher));
    }
    NV_STATIC_UNLOCK(nv_cipher_lock);
    return nv_nil;
}

/* CFB-8: encrypt the register, XOR one byte, shift the ciphertext byte in. */
static nv nv_crypto_cipher_update(nv handle, nv data) {
    long long h = nv_as_int(handle);
    int len;
    const char *in = nv_bin(data, &len);
    NvCipher *c;
    char *out;
    int i;
    out = (char *)nv_alloc_atomic((size_t)len + 1);
    NV_STATIC_LOCK(nv_cipher_lock);
    if (h < 0 || h >= nv_cipher_count || !nv_ciphers[h].used) {
        NV_STATIC_UNLOCK(nv_cipher_lock);
        return nv_str("");
    }
    c = &nv_ciphers[h];
    for (i = 0; i < len; i++) {
        unsigned char keystream[16];
        unsigned char plain = (unsigned char)in[i];
        unsigned char cipher;
        nv_aes_encrypt_block(c->rk, c->iv, keystream);
        cipher = (unsigned char)(plain ^ keystream[0]);
        memmove(c->iv, c->iv + 1, 15);
        c->iv[15] = c->encrypt ? cipher : plain;
        out[i] = (char)cipher;
    }
    NV_STATIC_UNLOCK(nv_cipher_lock);
    out[len] = 0;
    return nv_str_own(out, len);
}

/* SHA-256, as FIPS 180-4 defines it. Written out here rather than linked
 * against a library, so that a Novus program still needs nothing but a C
 * compiler. */

static const uint32_t nv_sha256_k[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

static uint32_t nv_sha256_rotr(uint32_t v, int n) { return (v >> n) | (v << (32 - n)); }

static void nv_sha256_block(uint32_t *h, const unsigned char *p) {
    uint32_t w[64], a, b, c, d, e, f, g, hh;
    int i;
    for (i = 0; i < 16; i++) {
        w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) |
               ((uint32_t)p[i * 4 + 2] << 8) | (uint32_t)p[i * 4 + 3];
    }
    for (i = 16; i < 64; i++) {
        uint32_t s0 = nv_sha256_rotr(w[i - 15], 7) ^ nv_sha256_rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = nv_sha256_rotr(w[i - 2], 17) ^ nv_sha256_rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = h[0]; b = h[1]; c = h[2]; d = h[3]; e = h[4]; f = h[5]; g = h[6]; hh = h[7];
    for (i = 0; i < 64; i++) {
        uint32_t s1 = nv_sha256_rotr(e, 6) ^ nv_sha256_rotr(e, 11) ^ nv_sha256_rotr(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = hh + s1 + ch + nv_sha256_k[i] + w[i];
        uint32_t s0 = nv_sha256_rotr(a, 2) ^ nv_sha256_rotr(a, 13) ^ nv_sha256_rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;
        hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

static void nv_sha256(const unsigned char *data, size_t len, unsigned char *out) {
    uint32_t h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                     0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    unsigned char tail[128];
    size_t i, rest, total;
    uint64_t bits = (uint64_t)len * 8;
    for (i = 0; i + 64 <= len; i += 64) {
        nv_sha256_block(h, data + i);
    }
    rest = len - i;
    memcpy(tail, data + i, rest);
    tail[rest++] = 0x80;
    total = (rest > 56) ? 128 : 64;
    memset(tail + rest, 0, total - rest);
    for (i = 0; i < 8; i++) {
        tail[total - 1 - i] = (unsigned char)(bits >> (i * 8));
    }
    nv_sha256_block(h, tail);
    if (total == 128) {
        nv_sha256_block(h, tail + 64);
    }
    for (i = 0; i < 8; i++) {
        out[i * 4] = (unsigned char)(h[i] >> 24);
        out[i * 4 + 1] = (unsigned char)(h[i] >> 16);
        out[i * 4 + 2] = (unsigned char)(h[i] >> 8);
        out[i * 4 + 3] = (unsigned char)h[i];
    }
}

/* ---- hashes and randomness for Novus ---- */

static nv nv_crypto_sha256(nv data) {
    int len;
    const char *bytes = nv_bin(data, &len);
    unsigned char digest[32];
    nv_sha256((const unsigned char *)bytes, (size_t)len, digest);
    return nv_strn((const char *)digest, 32);
}

static nv nv_crypto_sha1(nv data) {
    int len;
    const char *bytes = nv_bin(data, &len);
    unsigned char digest[20];
    nv_sha1((const unsigned char *)bytes, (size_t)len, digest);
    return nv_strn((const char *)digest, 20);
}

static nv nv_crypto_md5(nv data) {
    int len;
    const char *bytes = nv_bin(data, &len);
    unsigned char digest[16];
    nv_md5((const unsigned char *)bytes, (size_t)len, digest);
    return nv_strn((const char *)digest, 16);
}

/* Minecraft's session digest: SHA-1 read as a signed big endian number and
 * printed in hex, negative values as the two's complement with a leading "-". */
static nv nv_crypto_mc_digest(nv data) {
    int len;
    const char *bytes = nv_bin(data, &len);
    unsigned char digest[20];
    int negative;
    int i;
    char hex[48];
    int at = 0;
    int leading = 1;
    nv_sha1((const unsigned char *)bytes, (size_t)len, digest);
    negative = (digest[0] & 0x80) != 0;
    if (negative) {
        int carry = 1;
        for (i = 19; i >= 0; i--) {
            int value = (~digest[i] & 0xff) + carry;
            digest[i] = (unsigned char)(value & 0xff);
            carry = value >> 8;
        }
        hex[at++] = '-';
    }
    for (i = 0; i < 20; i++) {
        static const char *digits = "0123456789abcdef";
        int hi = digest[i] >> 4;
        int lo = digest[i] & 0xf;
        if (leading && hi == 0) {
            /* skip */
        } else {
            hex[at++] = digits[hi];
            leading = 0;
        }
        if (leading && lo == 0) {
            continue;
        }
        hex[at++] = digits[lo];
        leading = 0;
    }
    if (at == 0 || (at == 1 && hex[0] == '-')) {
        hex[at++] = '0';
    }
    return nv_strn(hex, at);
}

/* Fills `out` with `count` cryptographically strong random bytes using OS
 * CSPRNGs (RtlGenRandom on Windows, cached /dev/urandom fd on Unix). */
NV_STATIC_MUTEX(nv_rand_lock);

static void nv_random_bytes_into(unsigned char *out, int count) {
    if (count <= 0) {
        return;
    }
#ifdef _WIN32
    {
        typedef BOOLEAN(WINAPI *NvRtlGenRandomFn)(PVOID, ULONG);
        static NvRtlGenRandomFn rtlGenRandom = 0;
        static int probed = 0;
        if (!NV_ATOMIC_LOAD(&probed)) {
            NV_STATIC_LOCK(nv_rand_lock);
            if (!NV_ATOMIC_LOAD(&probed)) {
                HMODULE h = LoadLibraryA("advapi32.dll");
                if (h) {
                    rtlGenRandom = (NvRtlGenRandomFn)(void *)GetProcAddress(h, "SystemFunction036");
                }
                NV_ATOMIC_STORE(&probed, 1);
            }
            NV_STATIC_UNLOCK(nv_rand_lock);
        }
        if (rtlGenRandom && rtlGenRandom(out, (ULONG)count)) {
            return;
        }
    }
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
    arc4random_buf(out, (size_t)count);
    return;
#else
#if defined(__linux__) && defined(SYS_getrandom)
    {
        int got = 0;
        while (got < count) {
            long n = syscall(SYS_getrandom, out + got, (size_t)(count - got), 0);
            if (n > 0) {
                got += (int)n;
            } else if (n < 0 && errno == EINTR) {
                continue;
            } else {
                break;
            }
        }
        if (got == count) {
            return;
        }
    }
#endif
    {
        static int urandomFd = -2;
        int fd = NV_ATOMIC_LOAD(&urandomFd);
        if (fd == -2) {
            NV_STATIC_LOCK(nv_rand_lock);
            fd = NV_ATOMIC_LOAD(&urandomFd);
            if (fd == -2) {
#ifdef O_CLOEXEC
                fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
#else
                fd = open("/dev/urandom", O_RDONLY);
#endif
                NV_ATOMIC_STORE(&urandomFd, fd);
            }
            NV_STATIC_UNLOCK(nv_rand_lock);
        }
        if (fd >= 0) {
            int got = 0;
            while (got < count) {
                ssize_t n = read(fd, out + got, (size_t)(count - got));
                if (n > 0) {
                    got += (int)n;
                } else if (n < 0 && errno == EINTR) {
                    continue;
                } else {
                    break;
                }
            }
            if (got == count) {
                return;
            }
        }
    }
#endif
    nv_error("crypto: OS cryptographic random source unavailable");
}

static nv nv_crypto_random(nv count) {
    long long n = nv_as_int(count);
    char *buf;
    if (n <= 0) {
        return &nv_empty_str_val;
    }
    nv_check_text_length((size_t)n);
    buf = (char *)nv_alloc_atomic((size_t)n + 1);
    nv_random_bytes_into((unsigned char *)buf, (int)n);
    buf[n] = 0;
    return nv_str_own(buf, (int)n);
}

/* Canonical UUID text ("xxxxxxxx-xxxx-...") of 16 raw bytes. */
static nv nv_crypto_uuid_text(nv data) {
    static const char *digits = "0123456789abcdef";
    int len;
    const char *bytes = nv_bin(data, &len);
    char out[36];
    int at = 0;
    int i;
    if (len < 16) {
        return nv_str("");
    }
    for (i = 0; i < 16; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10) {
            out[at++] = '-';
        }
        out[at++] = digits[((unsigned char)bytes[i]) >> 4];
        out[at++] = digits[((unsigned char)bytes[i]) & 0xf];
    }
    return nv_strn(out, at);
}

/* ---- SHA-512 (FIPS 180-4), HMAC-SHA256 (RFC 2104), HKDF-SHA256 (RFC 5869), timingSafeEqual ---- */

static const uint64_t nv_sha512_k[80] = {
    0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
    0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
    0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
    0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
    0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
    0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
    0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
    0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
    0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
    0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
    0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
    0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
    0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
    0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
    0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL
};

static inline uint64_t nv_sha512_rotr(uint64_t v, int n) { return (v >> n) | (v << (64 - n)); }

static void nv_sha512_block(uint64_t *h, const unsigned char *p) {
    uint64_t w[80], a, b, c, d, e, f, g, hh;
    int i;
    for (i = 0; i < 16; i++) {
        w[i] = ((uint64_t)p[i * 8 + 0] << 56) | ((uint64_t)p[i * 8 + 1] << 48) |
               ((uint64_t)p[i * 8 + 2] << 40) | ((uint64_t)p[i * 8 + 3] << 32) |
               ((uint64_t)p[i * 8 + 4] << 24) | ((uint64_t)p[i * 8 + 5] << 16) |
               ((uint64_t)p[i * 8 + 6] << 8)  | ((uint64_t)p[i * 8 + 7]);
    }
    for (i = 16; i < 80; i++) {
        uint64_t s0 = nv_sha512_rotr(w[i - 15], 1) ^ nv_sha512_rotr(w[i - 15], 8) ^ (w[i - 15] >> 7);
        uint64_t s1 = nv_sha512_rotr(w[i - 2], 19) ^ nv_sha512_rotr(w[i - 2], 61) ^ (w[i - 2] >> 6);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = h[0]; b = h[1]; c = h[2]; d = h[3]; e = h[4]; f = h[5]; g = h[6]; hh = h[7];
    for (i = 0; i < 80; i++) {
        uint64_t s1 = nv_sha512_rotr(e, 14) ^ nv_sha512_rotr(e, 18) ^ nv_sha512_rotr(e, 41);
        uint64_t ch = (e & f) ^ (~e & g);
        uint64_t t1 = hh + s1 + ch + nv_sha512_k[i] + w[i];
        uint64_t s0 = nv_sha512_rotr(a, 28) ^ nv_sha512_rotr(a, 34) ^ nv_sha512_rotr(a, 39);
        uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint64_t t2 = s0 + maj;
        hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

static void nv_sha512(const unsigned char *data, size_t len, unsigned char *out) {
    uint64_t h[8] = {
        0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
        0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
    };
    unsigned char tail[256];
    size_t i, rest, total;
    uint64_t bitsLo = (uint64_t)len * 8ULL;
    uint64_t bitsHi = (uint64_t)len >> 61;
    for (i = 0; i + 128 <= len; i += 128) {
        nv_sha512_block(h, data + i);
    }
    rest = len - i;
    memcpy(tail, data + i, rest);
    tail[rest++] = 0x80;
    total = (rest > 112) ? 256 : 128;
    memset(tail + rest, 0, total - rest);
    for (i = 0; i < 8; i++) {
        tail[total - 1 - i] = (unsigned char)(bitsLo >> (i * 8));
        tail[total - 9 - i] = (unsigned char)(bitsHi >> (i * 8));
    }
    nv_sha512_block(h, tail);
    if (total == 256) {
        nv_sha512_block(h, tail + 128);
    }
    for (i = 0; i < 8; i++) {
        out[i * 8 + 0] = (unsigned char)(h[i] >> 56);
        out[i * 8 + 1] = (unsigned char)(h[i] >> 48);
        out[i * 8 + 2] = (unsigned char)(h[i] >> 40);
        out[i * 8 + 3] = (unsigned char)(h[i] >> 32);
        out[i * 8 + 4] = (unsigned char)(h[i] >> 24);
        out[i * 8 + 5] = (unsigned char)(h[i] >> 16);
        out[i * 8 + 6] = (unsigned char)(h[i] >> 8);
        out[i * 8 + 7] = (unsigned char)(h[i]);
    }
}

static nv nv_crypto_sha512(nv data) {
    int len;
    const char *bytes = nv_bin(data, &len);
    unsigned char digest[64];
    nv_sha512((const unsigned char *)bytes, (size_t)len, digest);
    return nv_strn((const char *)digest, 64);
}

static void nv_hmac_sha256(const unsigned char *key, size_t klen, const unsigned char *msg, size_t mlen, unsigned char out[32]) {
    unsigned char kblock[64];
    unsigned char ipad[64], opad[64];
    unsigned char innerHash[32];
    unsigned char outerBuf[96];
    unsigned char *innerBuf;
    size_t i;
    memset(kblock, 0, 64);
    if (klen > 64) {
        nv_sha256(key, klen, kblock);
    } else if (klen > 0) {
        memcpy(kblock, key, klen);
    }
    for (i = 0; i < 64; i++) {
        ipad[i] = (unsigned char)(kblock[i] ^ 0x36u);
        opad[i] = (unsigned char)(kblock[i] ^ 0x5cu);
    }
    innerBuf = (unsigned char *)malloc(64 + mlen);
    if (!innerBuf) {
        nv_error("out of memory in hmacSha256");
    }
    memcpy(innerBuf, ipad, 64);
    if (mlen > 0) {
        memcpy(innerBuf + 64, msg, mlen);
    }
    nv_sha256(innerBuf, 64 + mlen, innerHash);
    free(innerBuf);
    memcpy(outerBuf, opad, 64);
    memcpy(outerBuf + 64, innerHash, 32);
    nv_sha256(outerBuf, 96, out);
    nv_memzero(kblock, sizeof(kblock));
    nv_memzero(ipad, sizeof(ipad));
    nv_memzero(opad, sizeof(opad));
}

static nv nv_crypto_hmac_sha256(nv keyVal, nv dataVal) {
    int klen, dlen;
    const char *key = nv_bin(keyVal, &klen);
    const char *data = nv_bin(dataVal, &dlen);
    unsigned char mac[32];
    nv_hmac_sha256((const unsigned char *)key, (size_t)klen, (const unsigned char *)data, (size_t)dlen, mac);
    return nv_strn((const char *)mac, 32);
}

static nv nv_crypto_hkdf_sha256(nv ikmVal, nv saltVal, nv infoVal, nv lengthVal) {
    int ikmLen, saltLen, infoLen;
    const char *ikm = nv_bin(ikmVal, &ikmLen);
    const char *salt = nv_bin(saltVal, &saltLen);
    const char *info = nv_bin(infoVal, &infoLen);
    long long want = nv_as_int(lengthVal);
    unsigned char zeroSalt[32];
    unsigned char prk[32];
    unsigned char prev[32];
    unsigned char *stepBuf;
    char *outBuf;
    nv res;
    int blocks, blk, written = 0;
    if (want <= 0) {
        return &nv_empty_str_val;
    }
    if (want > 255 * 32) {
        nv_error("crypto.hkdfSha256: length %lld exceeds max 8160 bytes", want);
    }
    memset(zeroSalt, 0, sizeof(zeroSalt));
    if (saltLen > 0) {
        nv_hmac_sha256((const unsigned char *)salt, (size_t)saltLen, (const unsigned char *)ikm, (size_t)ikmLen, prk);
    } else {
        nv_hmac_sha256(zeroSalt, 32, (const unsigned char *)ikm, (size_t)ikmLen, prk);
    }
    stepBuf = (unsigned char *)malloc(32 + (size_t)infoLen + 1);
    if (!stepBuf) {
        nv_error("out of memory in hkdfSha256");
    }
    res = nv_str_alloc_fused((int)want, &outBuf);
    blocks = (int)((want + 31) / 32);
    for (blk = 1; blk <= blocks; blk++) {
        size_t pos = 0;
        int copyLen;
        if (blk > 1) {
            memcpy(stepBuf, prev, 32);
            pos = 32;
        }
        if (infoLen > 0) {
            memcpy(stepBuf + pos, info, (size_t)infoLen);
            pos += (size_t)infoLen;
        }
        stepBuf[pos++] = (unsigned char)blk;
        nv_hmac_sha256(prk, 32, stepBuf, pos, prev);
        copyLen = (int)(want - written);
        if (copyLen > 32) {
            copyLen = 32;
        }
        memcpy(outBuf + written, prev, (size_t)copyLen);
        written += copyLen;
    }
    nv_memzero(prk, sizeof(prk));
    nv_memzero(prev, sizeof(prev));
    free(stepBuf);
    return res;
}

static nv nv_crypto_timing_safe_equal(nv aVal, nv bVal) {
    int alen, blen;
    const unsigned char *a = (const unsigned char *)nv_bin(aVal, &alen);
    const unsigned char *b = (const unsigned char *)nv_bin(bVal, &blen);
    int maxLen = alen > blen ? alen : blen;
    volatile unsigned char diff = (unsigned char)(alen != blen ? 1u : 0u);
    int i;
    for (i = 0; i < maxLen; i++) {
        unsigned char ca = i < alen ? a[i] : 0u;
        unsigned char cb = i < blen ? b[i] : 0u;
        diff = (unsigned char)(diff | (unsigned char)(ca ^ cb));
    }
    return nv_bool(diff == 0);
}

/* ---- HMAC-SHA512 (RFC 2104) & PBKDF2-HMAC-SHA256 (RFC 2898) ---- */

static void nv_hmac_sha512(const unsigned char *key, size_t klen, const unsigned char *msg, size_t mlen, unsigned char out[64]) {
    unsigned char kblock[128], ipad[128], opad[128], innerHash[64], outerBuf[192];
    unsigned char *innerBuf;
    size_t i;
    memset(kblock, 0, 128);
    if (klen > 128) {
        nv_sha512(key, klen, kblock);
    } else if (klen > 0) {
        memcpy(kblock, key, klen);
    }
    for (i = 0; i < 128; i++) {
        ipad[i] = (unsigned char)(kblock[i] ^ 0x36u);
        opad[i] = (unsigned char)(kblock[i] ^ 0x5cu);
    }
    innerBuf = (unsigned char *)malloc(128 + mlen);
    if (!innerBuf) {
        nv_memzero(kblock, sizeof(kblock));
        nv_memzero(ipad, sizeof(ipad));
        nv_memzero(opad, sizeof(opad));
        nv_error("out of memory in hmacSha512");
    }
    memcpy(innerBuf, ipad, 128);
    if (mlen > 0) {
        memcpy(innerBuf + 128, msg, mlen);
    }
    nv_sha512(innerBuf, 128 + mlen, innerHash);
    nv_memzero(innerBuf, 128 + mlen);
    free(innerBuf);
    memcpy(outerBuf, opad, 128);
    memcpy(outerBuf + 128, innerHash, 64);
    nv_sha512(outerBuf, 192, out);
    nv_memzero(kblock, sizeof(kblock));
    nv_memzero(ipad, sizeof(ipad));
    nv_memzero(opad, sizeof(opad));
    nv_memzero(innerHash, sizeof(innerHash));
    nv_memzero(outerBuf, sizeof(outerBuf));
}

static nv nv_crypto_hmac_sha512(nv keyVal, nv dataVal) {
    int klen, dlen;
    const char *key = nv_bin(keyVal, &klen);
    const char *data = nv_bin(dataVal, &dlen);
    unsigned char mac[64];
    nv_hmac_sha512((const unsigned char *)key, (size_t)klen, (const unsigned char *)data, (size_t)dlen, mac);
    {
        nv out = nv_strn((const char *)mac, 64);
        nv_memzero(mac, sizeof(mac));
        return out;
    }
}

static nv nv_crypto_pbkdf2_sha256(nv passVal, nv saltVal, nv iterVal, nv lenVal) {
    int plen, slen;
    const unsigned char *pass = (const unsigned char *)nv_bin(passVal, &plen);
    const unsigned char *salt = (const unsigned char *)nv_bin(saltVal, &slen);
    long long iters = nv_as_int(iterVal);
    long long dkLen = nv_as_int(lenVal);
    unsigned char *saltBlock;
    unsigned char u[32], t[32];
    char *outBuf;
    nv res;
    int blocks, blk, written = 0;
    if (iters < 1 || iters > 10000000) {
        nv_error("crypto.pbkdf2Sha256: iterations %lld out of range (1..10000000)", iters);
    }
    if (dkLen <= 0) {
        return &nv_empty_str_val;
    }
    if (dkLen > 65536) {
        nv_error("crypto.pbkdf2Sha256: length %lld exceeds max 65536 bytes", dkLen);
    }
    saltBlock = (unsigned char *)malloc((size_t)slen + 4);
    if (!saltBlock) {
        nv_error("out of memory in pbkdf2Sha256");
    }
    if (slen > 0) {
        memcpy(saltBlock, salt, (size_t)slen);
    }
    res = nv_str_alloc_fused((int)dkLen, &outBuf);
    blocks = (int)((dkLen + 31) / 32);
    for (blk = 1; blk <= blocks; blk++) {
        long long iter;
        int i, copyLen;
        saltBlock[slen] = (unsigned char)((blk >> 24) & 0xff);
        saltBlock[slen + 1] = (unsigned char)((blk >> 16) & 0xff);
        saltBlock[slen + 2] = (unsigned char)((blk >> 8) & 0xff);
        saltBlock[slen + 3] = (unsigned char)(blk & 0xff);
        nv_hmac_sha256(pass, (size_t)plen, saltBlock, (size_t)slen + 4, u);
        memcpy(t, u, 32);
        for (iter = 1; iter < iters; iter++) {
            nv_hmac_sha256(pass, (size_t)plen, u, 32, u);
            for (i = 0; i < 32; i++) {
                t[i] ^= u[i];
            }
        }
        copyLen = (int)(dkLen - written);
        if (copyLen > 32) {
            copyLen = 32;
        }
        memcpy(outBuf + written, t, (size_t)copyLen);
        written += copyLen;
    }
    nv_memzero(u, sizeof(u));
    nv_memzero(t, sizeof(t));
    nv_memzero(saltBlock, (size_t)slen + 4);
    free(saltBlock);
    return res;
}

/* ---- ChaCha20-Poly1305 AEAD (RFC 8439) ---- */

static inline uint32_t nv_le32_read(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline void nv_le32_write(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
    p[2] = (unsigned char)((v >> 16) & 0xffu);
    p[3] = (unsigned char)((v >> 24) & 0xffu);
}

#define NV_CHACHA_QR(a, b, c, d) do { \
    (a) += (b); (d) ^= (a); (d) = nv_rotl32((d), 16); \
    (c) += (d); (b) ^= (c); (b) = nv_rotl32((b), 12); \
    (a) += (b); (d) ^= (a); (d) = nv_rotl32((d), 8); \
    (c) += (d); (b) ^= (c); (b) = nv_rotl32((b), 7); \
} while (0)

static void nv_chacha20_block(const unsigned char key[32], uint32_t counter, const unsigned char nonce[12], unsigned char out[64]) {
    uint32_t s[16], x[16];
    int i;
    s[0] = 0x61707865u; s[1] = 0x3320646eu; s[2] = 0x79622d32u; s[3] = 0x6b206574u;
    for (i = 0; i < 8; i++) {
        s[4 + i] = nv_le32_read(key + i * 4);
    }
    s[12] = counter;
    s[13] = nv_le32_read(nonce);
    s[14] = nv_le32_read(nonce + 4);
    s[15] = nv_le32_read(nonce + 8);
    memcpy(x, s, sizeof(s));
    for (i = 0; i < 10; i++) {
        NV_CHACHA_QR(x[0], x[4], x[8], x[12]);
        NV_CHACHA_QR(x[1], x[5], x[9], x[13]);
        NV_CHACHA_QR(x[2], x[6], x[10], x[14]);
        NV_CHACHA_QR(x[3], x[7], x[11], x[15]);
        NV_CHACHA_QR(x[0], x[5], x[10], x[15]);
        NV_CHACHA_QR(x[1], x[6], x[11], x[12]);
        NV_CHACHA_QR(x[2], x[7], x[8], x[13]);
        NV_CHACHA_QR(x[3], x[4], x[9], x[14]);
    }
    for (i = 0; i < 16; i++) {
        nv_le32_write(out + i * 4, x[i] + s[i]);
    }
    nv_memzero(s, sizeof(s));
    nv_memzero(x, sizeof(x));
}

static void nv_chacha20_xor(const unsigned char key[32], uint32_t counter, const unsigned char nonce[12],
                            const unsigned char *in, size_t len, unsigned char *out) {
    unsigned char block[64];
    size_t pos = 0;
    while (pos < len) {
        size_t chunk = len - pos;
        size_t i;
        if (chunk > 64) {
            chunk = 64;
        }
        nv_chacha20_block(key, counter++, nonce, block);
        for (i = 0; i < chunk; i++) {
            out[pos + i] = (unsigned char)(in[pos + i] ^ block[i]);
        }
        pos += chunk;
    }
    nv_memzero(block, sizeof(block));
}

typedef struct {
    uint32_t r[5];
    uint32_t h[5];
    uint32_t pad[4];
    unsigned char buf[16];
    size_t leftover;
} NvPoly1305;

static void nv_poly1305_init(NvPoly1305 *st, const unsigned char key[32]) {
    st->r[0] = (nv_le32_read(key + 0)) & 0x3ffffffu;
    st->r[1] = (nv_le32_read(key + 3) >> 2) & 0x3ffff03u;
    st->r[2] = (nv_le32_read(key + 6) >> 4) & 0x3ffc0ffu;
    st->r[3] = (nv_le32_read(key + 9) >> 6) & 0x3f03fffu;
    st->r[4] = (nv_le32_read(key + 12) >> 8) & 0x00fffffu;
    st->h[0] = st->h[1] = st->h[2] = st->h[3] = st->h[4] = 0;
    st->pad[0] = nv_le32_read(key + 16);
    st->pad[1] = nv_le32_read(key + 20);
    st->pad[2] = nv_le32_read(key + 24);
    st->pad[3] = nv_le32_read(key + 28);
    st->leftover = 0;
}

static void nv_poly1305_blocks(NvPoly1305 *st, const unsigned char *m, size_t bytes, int finalBlock) {
    uint32_t hibit = finalBlock ? 0u : (1u << 24);
    uint32_t r0 = st->r[0], r1 = st->r[1], r2 = st->r[2], r3 = st->r[3], r4 = st->r[4];
    uint32_t s1 = r1 * 5u, s2 = r2 * 5u, s3 = r3 * 5u, s4 = r4 * 5u;
    uint32_t h0 = st->h[0], h1 = st->h[1], h2 = st->h[2], h3 = st->h[3], h4 = st->h[4];
    while (bytes >= 16) {
        uint64_t d0, d1, d2, d3, d4;
        uint32_t c;
        h0 += (nv_le32_read(m + 0)) & 0x3ffffffu;
        h1 += (nv_le32_read(m + 3) >> 2) & 0x3ffffffu;
        h2 += (nv_le32_read(m + 6) >> 4) & 0x3ffffffu;
        h3 += (nv_le32_read(m + 9) >> 6) & 0x3ffffffu;
        h4 += (nv_le32_read(m + 12) >> 8) | hibit;
        d0 = (uint64_t)h0 * r0 + (uint64_t)h1 * s4 + (uint64_t)h2 * s3 + (uint64_t)h3 * s2 + (uint64_t)h4 * s1;
        d1 = (uint64_t)h0 * r1 + (uint64_t)h1 * r0 + (uint64_t)h2 * s4 + (uint64_t)h3 * s3 + (uint64_t)h4 * s2;
        d2 = (uint64_t)h0 * r2 + (uint64_t)h1 * r1 + (uint64_t)h2 * r0 + (uint64_t)h3 * s4 + (uint64_t)h4 * s3;
        d3 = (uint64_t)h0 * r3 + (uint64_t)h1 * r2 + (uint64_t)h2 * r1 + (uint64_t)h3 * r0 + (uint64_t)h4 * s4;
        d4 = (uint64_t)h0 * r4 + (uint64_t)h1 * r3 + (uint64_t)h2 * r2 + (uint64_t)h3 * r1 + (uint64_t)h4 * r0;
        c = (uint32_t)(d0 >> 26); h0 = (uint32_t)d0 & 0x3ffffffu;
        d1 += c; c = (uint32_t)(d1 >> 26); h1 = (uint32_t)d1 & 0x3ffffffu;
        d2 += c; c = (uint32_t)(d2 >> 26); h2 = (uint32_t)d2 & 0x3ffffffu;
        d3 += c; c = (uint32_t)(d3 >> 26); h3 = (uint32_t)d3 & 0x3ffffffu;
        d4 += c; c = (uint32_t)(d4 >> 26); h4 = (uint32_t)d4 & 0x3ffffffu;
        h0 += c * 5u; c = h0 >> 26; h0 &= 0x3ffffffu;
        h1 += c;
        m += 16;
        bytes -= 16;
    }
    st->h[0] = h0; st->h[1] = h1; st->h[2] = h2; st->h[3] = h3; st->h[4] = h4;
}

static void nv_poly1305_update(NvPoly1305 *st, const unsigned char *m, size_t bytes) {
    if (st->leftover) {
        size_t want = 16 - st->leftover;
        if (want > bytes) { want = bytes; }
        memcpy(st->buf + st->leftover, m, want);
        bytes -= want;
        m += want;
        st->leftover += want;
        if (st->leftover < 16) { return; }
        nv_poly1305_blocks(st, st->buf, 16, 0);
        st->leftover = 0;
    }
    if (bytes >= 16) {
        size_t want = bytes & ~(size_t)15;
        nv_poly1305_blocks(st, m, want, 0);
        m += want;
        bytes -= want;
    }
    if (bytes) {
        memcpy(st->buf, m, bytes);
        st->leftover = bytes;
    }
}

static void nv_poly1305_pad16(NvPoly1305 *st, size_t len) {
    static const unsigned char zeros[16] = {0};
    size_t rem = len & 15u;
    if (rem) {
        nv_poly1305_update(st, zeros, 16 - rem);
    }
}

static void nv_poly1305_finish(NvPoly1305 *st, unsigned char mac[16]) {
    uint32_t h0, h1, h2, h3, h4, c, g0, g1, g2, g3, g4, mask;
    uint64_t f;
    if (st->leftover) {
        size_t i = st->leftover;
        st->buf[i++] = 1;
        while (i < 16) { st->buf[i++] = 0; }
        nv_poly1305_blocks(st, st->buf, 16, 1);
    }
    h0 = st->h[0]; h1 = st->h[1]; h2 = st->h[2]; h3 = st->h[3]; h4 = st->h[4];
    c = h1 >> 26; h1 &= 0x3ffffffu;
    h2 += c; c = h2 >> 26; h2 &= 0x3ffffffu;
    h3 += c; c = h3 >> 26; h3 &= 0x3ffffffu;
    h4 += c; c = h4 >> 26; h4 &= 0x3ffffffu;
    h0 += c * 5u; c = h0 >> 26; h0 &= 0x3ffffffu;
    h1 += c;
    g0 = h0 + 5u; c = g0 >> 26; g0 &= 0x3ffffffu;
    g1 = h1 + c; c = g1 >> 26; g1 &= 0x3ffffffu;
    g2 = h2 + c; c = g2 >> 26; g2 &= 0x3ffffffu;
    g3 = h3 + c; c = g3 >> 26; g3 &= 0x3ffffffu;
    g4 = h4 + c - (1u << 26);
    mask = (g4 >> 31) - 1u;
    g0 &= mask; g1 &= mask; g2 &= mask; g3 &= mask; g4 &= mask;
    mask = ~mask;
    h0 = (h0 & mask) | g0; h1 = (h1 & mask) | g1; h2 = (h2 & mask) | g2; h3 = (h3 & mask) | g3; h4 = (h4 & mask) | g4;
    h0 = (h0 | (h1 << 26)) & 0xffffffffu;
    h1 = ((h1 >> 6) | (h2 << 20)) & 0xffffffffu;
    h2 = ((h2 >> 12) | (h3 << 14)) & 0xffffffffu;
    h3 = ((h3 >> 18) | (h4 << 8)) & 0xffffffffu;
    f = (uint64_t)h0 + st->pad[0]; h0 = (uint32_t)f;
    f = (uint64_t)h1 + st->pad[1] + (f >> 32); h1 = (uint32_t)f;
    f = (uint64_t)h2 + st->pad[2] + (f >> 32); h2 = (uint32_t)f;
    f = (uint64_t)h3 + st->pad[3] + (f >> 32); h3 = (uint32_t)f;
    nv_le32_write(mac + 0, h0);
    nv_le32_write(mac + 4, h1);
    nv_le32_write(mac + 8, h2);
    nv_le32_write(mac + 12, h3);
    nv_memzero(st, sizeof(*st));
}

static void nv_aead_compute_tag(const unsigned char key[32], const unsigned char nonce[12],
                                const unsigned char *aad, size_t aadLen,
                                const unsigned char *ct, size_t ctLen, unsigned char tag[16]) {
    unsigned char otk[64];
    unsigned char lens[16];
    NvPoly1305 poly;
    nv_chacha20_block(key, 0u, nonce, otk);
    nv_poly1305_init(&poly, otk);
    if (aadLen > 0) {
        nv_poly1305_update(&poly, aad, aadLen);
        nv_poly1305_pad16(&poly, aadLen);
    }
    if (ctLen > 0) {
        nv_poly1305_update(&poly, ct, ctLen);
        nv_poly1305_pad16(&poly, ctLen);
    }
    nv_le32_write(lens + 0, (uint32_t)(aadLen & 0xffffffffu));
    nv_le32_write(lens + 4, (uint32_t)((uint64_t)aadLen >> 32));
    nv_le32_write(lens + 8, (uint32_t)(ctLen & 0xffffffffu));
    nv_le32_write(lens + 12, (uint32_t)((uint64_t)ctLen >> 32));
    nv_poly1305_update(&poly, lens, 16);
    nv_poly1305_finish(&poly, tag);
    nv_memzero(otk, sizeof(otk));
}

static nv nv_crypto_aead_encrypt(nv keyVal, nv nonceVal, nv ptVal, nv aadVal) {
    int klen, nlen, ptlen, aadlen;
    const unsigned char *key = (const unsigned char *)nv_bin(keyVal, &klen);
    const unsigned char *nonce = (const unsigned char *)nv_bin(nonceVal, &nlen);
    const unsigned char *pt = (const unsigned char *)nv_bin(ptVal, &ptlen);
    const unsigned char *aad = (const unsigned char *)nv_bin(aadVal, &aadlen);
    char *outBuf;
    nv res;
    if (klen != 32) {
        nv_error("crypto.aeadEncrypt: key must be 32 bytes (got %d)", klen);
    }
    if (nlen != 12) {
        nv_error("crypto.aeadEncrypt: nonce must be 12 bytes (got %d)", nlen);
    }
    nv_check_text_length((size_t)ptlen + 16);
    res = nv_str_alloc_fused(ptlen + 16, &outBuf);
    if (ptlen > 0) {
        nv_chacha20_xor(key, 1u, nonce, pt, (size_t)ptlen, (unsigned char *)outBuf);
    }
    nv_aead_compute_tag(key, nonce, aad, (size_t)aadlen, (const unsigned char *)outBuf, (size_t)ptlen,
                        (unsigned char *)(outBuf + ptlen));
    return res;
}

static nv nv_crypto_aead_decrypt(nv keyVal, nv nonceVal, nv sealedVal, nv aadVal) {
    int klen, nlen, slen, aadlen;
    const unsigned char *key = (const unsigned char *)nv_bin(keyVal, &klen);
    const unsigned char *nonce = (const unsigned char *)nv_bin(nonceVal, &nlen);
    const unsigned char *sealed = (const unsigned char *)nv_bin(sealedVal, &slen);
    const unsigned char *aad = (const unsigned char *)nv_bin(aadVal, &aadlen);
    unsigned char expectedTag[16];
    volatile unsigned char diff = 0;
    int i, ptlen;
    char *outBuf;
    nv res;
    if (klen != 32) {
        nv_error("crypto.aeadDecrypt: key must be 32 bytes (got %d)", klen);
    }
    if (nlen != 12) {
        nv_error("crypto.aeadDecrypt: nonce must be 12 bytes (got %d)", nlen);
    }
    if (slen < 16) {
        return nv_nil;
    }
    ptlen = slen - 16;
    nv_aead_compute_tag(key, nonce, aad, (size_t)aadlen, sealed, (size_t)ptlen, expectedTag);
    for (i = 0; i < 16; i++) {
        diff = (unsigned char)(diff | (unsigned char)(expectedTag[i] ^ sealed[ptlen + i]));
    }
    nv_memzero(expectedTag, sizeof(expectedTag));
    if (diff != 0) {
        return nv_nil;
    }
    if (ptlen == 0) {
        return &nv_empty_str_val;
    }
    res = nv_str_alloc_fused(ptlen, &outBuf);
    nv_chacha20_xor(key, 1u, nonce, sealed, (size_t)ptlen, (unsigned char *)outBuf);
    return res;
}

#endif /* NV_CRYPTO_H */
