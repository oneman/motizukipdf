# abcdemo: the abc conjecture, OpenAI's Dec 2026 paper, and the IUT route

A small C11 program that works through the core ideas of **"The abc conjecture"
(OpenAI, 11 December 2026, 82 pp., unreviewed)** with exact integer arithmetic.
It also shows the object the IUT route starts from, so the two can be compared.
It is standalone: it uses nothing from `src/` or `explorer/`.

```sh
make -C abc            # builds abc/abcdemo (any C11 compiler with __int128: gcc, clang)
make -C abc check      # 22 checks against independently known values
abc/abcdemo tour       # guided walk; press Enter between sections (--no-pause to stream)
```

## Commands

| command | what it shows | where in the paper |
|---|---|---|
| `triple A B [--E k]` | factorisations, rad(abc), quality q = log c / log rad(abc), the E-grouping x = ∏ G_e^e, and the **arithmetic saving**: the probe for a costs (H + log a)/2 at infinity, the divisible probes save (log a + log b + log c − R)/2 at the primes, the log a terms cancel, and the net is (R − H)/2 | §1.6, §4.2–4.3, (4.3), (4.7) |
| `search N [--q Q] [--top K] [--eta η] [--json]` | every primitive a + b = c with c ≤ N and q ≥ Q, the count of abc hits (c > rad), and with `--eta` the census of **exceptional ranges** I_j = [2^(2^j), 2^(2^(j+1))) | Theorem D, §13.1 |
| `family [J]` | 1 + (3^m − 1) = 3^m with m = 2^j: 2^(j+2) divides 3^m − 1, so c/rad(abc) ≥ 2^(j+1)/3 is unbounded and exponent exactly 1 is impossible | §1, p. 1 |
| `witt [P S [N]]` | Witt vectors W_s(F_p): ghost components, the slot recursion p^j F_j = C_j − Σ p^i F_i^(p^(j−i)), and the **integer map** Z/p^s → W_s(F_p), checked exhaustively to be a bijective ring map | §2.1, §2.3 |
| `frey A B` | the Frey–Hellegouarch curve y² = x(x − a)(x + b): Δ = 16(abc)², multiplicative reduction at odd p, Tate parameter ord_p(q) = 2·ord_p(abc), and the Szpiro ratio. This is where IUT starts. | §1.4; IUT IV Cor. 2.3 |
| `tower` | how large the explicit threshold tow_6(10^15 N) of Theorem A is | Theorem A, §13.2 |
| `tour [A B] [--no-pause]` | all of the above in order, for one triple (default 2 + 3^10·109 = 23^5, the best known, q ≈ 1.6299) | the whole outline |

## Examples

```
$ abc/abcdemo triple 2 6436341
  2 + 6436341 = 6436343
  a = 2 = 2,  b = 6436341 = 3^10·109,  c = 6436343 = 23^5
  rad(abc) = 15042,  quality q = 1.629912
  ...
  at infinity, the probe for a costs   (H + log a)/2                 =  8.1853
  at the primes, the divisible probe   (log a + log b + log c - R)/2 = 11.2147
  net  = inf - fin  = -3.0294   ~  (R - H)/2 + O(1) = -3.0294
```

`abc/abcdemo search 1000000 --eta 0.25` takes about 9 s. It finds 1269 abc hits with c ≤ 10^6, and the best is 1 + 4374 = 4375 (q ≈ 1.5679).

## What the demo does not do

It does not check the proof. The paper's machinery after the saving consists of Witt-jet certificates
modulo large primes, polarization, packets and decoders, rational transport, and the
adelic comparison theorem for tensors from a companion paper. None of it can be run on numbers
of this size, and Theorem A's threshold is far beyond any computation. The demo covers
the parts that can be computed exactly: the statement, the arithmetic saving that drives the proof,
the Witt coordinates it is written in, and the counts behind Theorem D.

Writing `__int128` keeps 64-bit modular products exact. Inputs must satisfy c < 2^63.
