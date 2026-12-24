# Vyrobi textury (PNG) a zvuky (WAV) bez jakychkoli externich assetu.
import math, os, random, struct, sys, wave, zlib

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
SR = 32000


def png(path, w, h, rgb):
    raw = b"".join(b"\0" + bytes(rgb[y * w * 3:(y + 1) * w * 3]) for y in range(h))

    def ch(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + ch(b"IDAT", zlib.compress(raw, 6)) + ch(b"IEND", b""))


def rock(n=512):
    rnd = random.Random(7)
    H = [0.0] * (n * n)
    for per, amp in ((4, .30), (8, .24), (16, .16), (32, .12), (64, .09), (128, .06)):
        g = [[rnd.random() for _ in range(per)] for _ in range(per)]
        for y in range(n):
            fy = y * per / n
            iy = int(fy)
            ty = fy - iy
            ty = ty * ty * (3 - 2 * ty)
            r0, r1 = g[iy], g[(iy + 1) % per]
            for x in range(n):
                fx = x * per / n
                ix = int(fx)
                tx = fx - ix
                tx = tx * tx * (3 - 2 * tx)
                j = (ix + 1) % per
                a = r0[ix] + (r0[j] - r0[ix]) * tx
                b = r1[ix] + (r1[j] - r1[ix]) * tx
                H[y * n + x] += (a + (b - a) * ty) * amp
    # praskliny: hrany voronoi bunek
    k = 7
    pts = [[(cx + rnd.random(), cy + rnd.random(), rnd.random()) for cx in range(k)] for cy in range(k)]
    for y in range(n):
        py = y * k / n
        cy = int(py)
        for x in range(n):
            px = x * k / n
            cx = int(px)
            d1 = d2 = 9.0
            v = 0
            for oy in (-1, 0, 1):
                for ox in (-1, 0, 1):
                    q = pts[(cy + oy) % k][(cx + ox) % k]
                    qx = q[0] + (cx + ox) - (cx + ox) % k
                    qy = q[1] + (cy + oy) - (cy + oy) % k
                    d = math.hypot(px - qx, py - qy)
                    if d < d1:
                        d2, d1, v = d1, d, q[2]
                    elif d < d2:
                        d2 = d
            e = min(1.0, (d2 - d1) * 7)
            i = y * n + x
            H[i] = (H[i] + v * .18) * (.62 + .38 * e)
    lo, hi = min(H), max(H)
    H = [(v - lo) / (hi - lo) for v in H]
    a = bytearray()
    b = bytearray()
    for y in range(n):
        for x in range(n):
            v = H[y * n + x]
            c = int(255 * v)
            a += bytes((c, c, c))
            dx = H[y * n + (x + 1) % n] - H[y * n + (x - 1) % n]
            dy = H[((y + 1) % n) * n + x] - H[((y - 1) % n) * n + x]
            nx, ny = -dx * 5, -dy * 5
            l = math.sqrt(nx * nx + ny * ny + 1)
            b += bytes((int(127.5 + 127.5 * nx / l), int(127.5 + 127.5 * ny / l), int(127.5 + 127.5 / l)))
    png(os.path.join(OUT, "T_Rock.png"), n, n, a)
    png(os.path.join(OUT, "T_RockN.png"), n, n, b)


def save(name, s, gain=.85):
    m = max(1e-6, max(abs(v) for v in s))
    n = len(s)
    fade = min(300, n // 4)
    out = bytearray()
    for i, v in enumerate(s):
        g = gain / m
        if i > n - fade:
            g *= (n - i) / fade
        out += struct.pack("<h", int(max(-1, min(1, v * g)) * 32767))
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(bytes(out))


R = random.Random(3)


def noise(dur, lp, dec, hp=0.0):
    s, y, z = [], 0.0, 0.0
    for i in range(int(dur * SR)):
        x = R.uniform(-1, 1)
        y += (x - y) * lp
        z += (y - z) * hp
        s.append((y - z) * math.exp(-i / SR * dec))
    return s


def tone(dur, f, dec, harm=((1, 1),), vib=0.0, atk=.004):
    s, ph = [], 0.0
    for i in range(int(dur * SR)):
        t = i / SR
        fr = f(t) if callable(f) else f
        ph += 2 * math.pi * fr * (1 + vib * math.sin(t * 40)) / SR
        s.append(sum(a * math.sin(ph * h) for h, a in harm) * math.exp(-t * dec) * min(1, t / atk))
    return s


def mix(*parts):
    n = max(int(o * SR) + len(p) for p, _, o in parts)
    s = [0.0] * n
    for p, g, o in parts:
        k = int(o * SR)
        for i, v in enumerate(p):
            s[k + i] += v * g
    return s


def sounds():
    for i in range(3):
        save("S_Dig%d" % i, mix((noise(.22, .25 - i * .05, 26), 1, 0), (tone(.14, 150 - i * 18, 30), .8, 0),
                                (noise(.3, .5, 18, .2), .25, .05)))
    save("S_Clink", tone(.5, 2100, 11, ((1, 1), (1.51, .6), (2.76, .4), (4.1, .2))), .6)
    save("S_Ore", mix((tone(.35, 880, 9, ((1, 1), (2.01, .5))), .8, 0), (tone(.4, 1320, 8, ((1, 1), (2.01, .4))), .8, .07),
                      (noise(.15, .3, 30), .8, 0)), .7)
    save("S_Pop", tone(.12, lambda t: 380 + 3800 * t, 16), .6)
    save("S_Coin", mix((tone(.12, 1318, 14, ((1, 1), (3, .2))), 1, 0), (tone(.45, 1760, 8, ((1, 1), (3, .2))), 1, .08)), .55)
    save("S_Buy", mix(*[(tone(.4, f, 7, ((1, 1), (2, .4))), 1, i * .07) for i, f in enumerate((523, 659, 784, 1046))]), .6)
    save("S_Nope", mix((tone(.14, 170, 8, ((1, 1), (3, .5), (5, .3))), 1, 0), (tone(.2, 130, 8, ((1, 1), (3, .5), (5, .3))), 1, .15)), .55)
    save("S_Boom", mix((noise(1.6, .09, 3), 3.2, 0), (tone(1.2, lambda t: 90 * math.exp(-t * 3) + 28, 3), 1.3, 0), (noise(.2, .8, 25), .8, 0)), .95)
    save("S_Bonk", mix((tone(.5, lambda t: 260 + 340 * math.exp(-t * 14), 8, ((1, 1), (2.7, .3))), 1, 0), (noise(.06, .6, 60), .7, 0),
                       (tone(.45, lambda t: 500 + 900 * t, 6, vib=.12), .35, .1)))
    save("S_Swing", [v * math.sin(min(1, i / (.18 * SR)) * math.pi) for i, v in enumerate(noise(.18, .16, 2, .05))], .35)
    save("S_Rumble", [v * min(1, i / SR * 2) for i, v in enumerate(noise(3.4, .03, .55))], .9)
    save("S_Creak", mix((tone(.7, lambda t: 190 + 60 * math.sin(t * 9), 3, ((1, 1), (2, .7), (3, .5), (5, .3)), vib=.09), 1, 0), (noise(.3, .3, 14), .4, .2)), .6)
    save("S_Alarm", mix((tone(.32, 740, 1, ((1, 1), (3, .3))), 1, 0), (tone(.36, 555, 1, ((1, 1), (3, .3))), 1, .33)), .5)
    save("S_Step", noise(.08, .14, 45), .35)
    save("S_Win", mix(*[(tone(.7, f, 4, ((1, 1), (2, .5), (3, .25))), 1, o) for f, o in
                        ((523, 0), (523, .15), (523, .3), (698, .45), (880, .75), (784, .95), (1046, 1.15), (1396, 1.15))]), .7)
    save("S_Scan", mix((tone(.7, lambda t: 700 + 900 * t, 4), 1, 0), (tone(.6, lambda t: 700 + 900 * t, 5), .4, .22)), .5)
    save("S_Machine", mix((noise(.4, .12, 8), 1, 0), (tone(.3, 95, 9, ((1, 1), (2, .6), (3, .4))), .9, 0)), .5)
    for i in range(4):  # hornicke zamumlani
        syl = R.randint(3, 5)
        parts = []
        for s in range(syl):
            f0 = R.uniform(115, 185) * (1.3 if s == syl - 1 else 1)
            fm = R.uniform(3, 7)
            parts.append((tone(.17, lambda t, f0=f0: f0 * (1 + .25 * math.sin(t * 16)), 5,
                               tuple((h, 1 / (1 + abs(h - fm))) for h in range(1, 11)), atk=.02), 1, s * .14))
        save("S_Yell%d" % i, mix(*parts), .7)


def soft(s, edge):
    # fades in and out, so the next copy can start before this one ends and it sounds without a break
    k = int(edge * SR)
    return [v * min(1, i / k, (len(s) - i) / k) for i, v in enumerate(s)]


def factory():
    # zvuky tovarny: S_F*
    grind = noise(1.1, .2, 0, .03)
    save("S_FDrill", soft(mix((tone(1.1, 74, 0, ((1, 1), (2, .7), (3, .5), (5, .25)), vib=.02), 1, 0),
                              ([v * (.55 + .45 * math.sin(i / SR * 88)) for i, v in enumerate(grind)], 1.6, 0)), .3), .5)
    fire = mix((noise(1.7, .035, 0), 5, 0), *[(noise(.03, .5, 120), R.uniform(.3, .9), R.uniform(.1, 1.5)) for _ in range(16)])
    save("S_FFire", soft(fire, .4), .5)
    save("S_FPress", mix((noise(.35, .5, 9, .3), .35, 0), (tone(.16, lambda t: 150 - 300 * t, 22), 1.2, .3), (noise(.08, .3, 50), 1, .3),
                         (tone(.25, 640, 16, ((1, 1), (2.7, .4))), .25, .31), (noise(.4, .6, 10, .4), .3, .45)), .55)
    save("S_FHum", soft(mix((tone(1.1, 55, 0, ((1, 1), (2, .8), (4, .25))), 1, 0),
                            *[(tone(.07, 95, 40), .9, o * .11) for o in range(9)]), .3), .5)
    save("S_FFly", soft(tone(1.1, 210, 0, ((1, 1), (2, .35), (3, .2)), vib=.012), .3), .4)


if sys.argv[2:] == ["factory"]:
    R = random.Random(11)
    factory()
    print("synth ok")
    sys.exit()
rock()
sounds()
R = random.Random(11)
factory()
print("synth ok")
