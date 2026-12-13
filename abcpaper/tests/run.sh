#!/bin/sh
# abcpaper tests: the built-in self-checks, then known values from the paper and from the literature.
cd "$(dirname "$0")/.." || exit 1
A=./abcp
pass=0; fail=0
expect() {   # expect "name" "pattern" command...
    name=$1; pat=$2; shift 2
    if "$@" 2>&1 | grep -F -q -- "$pat"; then pass=$((pass + 1)); echo "ok    $name"
    else fail=$((fail + 1)); echo "FAIL  $name   (wanted: $pat)"; fi
}
expect "self-test"                         "0 failures"                         $A selftest
expect "Witt self-test, every (p, s)"      "witt self-test: 0 failures"         $A witt --selftest
expect "5 mod 8 in W_3(F_2) slots"         "slots (1, 0, 1)"                    $A witt --p 2 --s 3 --z 5
expect "paper's slot-1 formula"            "z1 + Δ1 - sum_a (C(p,a)/p) z0^(p-a) Δ0^a : ok" $A witt --p 3 --s 2 --z 4
expect "rad of 2 + 3^10 109 = 23^5"        "rad(abc) = 15042"                   $A triple 2 6436341
expect "quality of 2 + 3^10 109 = 23^5"    "q = H/R = 1.629912"                 $A triple 2 6436341
expect "E-grouping (4.3)"                  "R + eps H = 17.4573 : yes"          $A triple 2 6436341 --eta 0.1 --eps 0.5 --k 3 --T 4
expect "digit polynomials a_l(z) = A_l"    "a(z) = a ok, b(z) = b ok, c(z) = c ok" $A triple 2 6436341 --eta 0.1 --eps 0.5 --k 3 --T 4
expect "saving fails at a real triple"     "the local saving FAILS"             $A triple 2 6436341 --eta 0.1 --eps 0.5 --k 3 --T 4
expect "saving holds in the paper regime"  "the local saving HOLDS"             $A triple 1 2^1000000000000000 3^630929753571457 --hypothetical --eta 0.3 --paper --k 170000000000 --T 100000
expect "hypotheses hold in that regime"    "i.e. H >= 6.27e+14   holds"         $A triple 1 2^1000000000000000 3^630929753571457 --hypothetical --eta 0.3 --paper --k 170000000000 --T 100000
expect "31 abc hits with c <= 1000"        "rad(abc) < c: 31"                   $A search 1000
expect "best hit below 10^5"               "1         4374         4375          210  1.567887" $A search 100000
expect "least multiplier, eps = 1/2"       "maximiser"                          $A least 10000
expect "Lemma 3.2 dim V"                   "dim V = 5.36288e+06"                $A vanish --eps 0.009 --s 2 --p 3 --T0 60
expect "BCH moments (5.1)"                 "(5.1) fourth moment"                $A signs
expect "Koszul freeness to degree 3"       "free through degree 3"              $A signs
expect "normal form checks"                "unitriangular checks: 0 failures"   $A unitri --p 5 --s 3
expect "packets (6.1)"                     "<=  C_dim"                          $A unitri
expect "Hermite R_t R_-t = I"              "R_t R_-t = I                                       ok" $A hermite
expect "Lemma 7.3 height bound"            "10 m nu log(2 + m + |t|) = 138.1551 : yes" $A hermite
expect "move words <= U_s"                 "U_s = 3 s^3 2^s = 648 : yes"        $A hermite
expect "(11.1) and (11.2)"                 "100 e <= c0 : yes"                  $A tensor
expect "Figure 5 grouping m <= 40"         "for every m <= 40"                  $A tensor
expect "least B in (12.6)"                 "B > 1.333e+107"                     $A params
expect "Appendix A Witt length"            "s = 2^ceil(10^9/eta) = e^(1.386e+09)" $A params
expect "Theorem B, F = XY(X+Y)"            "(-128 : 3)"                         $A form abc --box 200
expect "Theorem B at (1 : 8)"              "N^(1) = 1.791759"                   $A form abc --P 1:8
expect "Mason-Stothers equality"           "(equality: extremal)"               $A mason
expect "Mason-Stothers rejects f+g != h"   "not a solution"                     $A mason t 1 t+2
expect "Frey a_p = +-1 at odd p | abc"     "checks: all hold"                   $A frey 2 6436341
expect "Frey v2(c4) = 4"                   "v_2(c4) = 4"                        $A frey 1 8
expect "3^(2^j) family v2 = j + 2"         "    5       32      7"              $A family --j 6
expect "Belyi genus 2"                     "so g = 2"                           $A belyi "(1 2 3 4 5)" "(1 2 3 4 5)"
expect "Belyi count n - (2g - 2)"          "= n - (2g - 2) = 3 : yes"           $A belyi "(1 2 3 4 5)" "(1 2 3 4 5)"
expect "(17.1) for a plane quartic"        "equal (exactly, times N)"           $A rh --N 4
expect "status table"                      "IMPORTED [34, Thm A.1]"             $A status
expect "(2.1) formula = bignum probes"     ": agree"                            $A saving 2 6436341
expect "(2.1) best choice at 23^5 fails"   "best: E = 3, b = 2: sum/T = +3.1126" $A saving 2 6436341
expect "(2.1) recipe at 23^5"              "29996 empty factors cost 1.107e+06 H" $A saving 2 6436341
expect "(2.1) crossover, best choice"      "(2.1) with zeta = eta/4       H = 81.5" $A saving 2 6436341
expect "(2.1) crossover, recipe"           "(E = ceil(3000/eta))       H = 1.484e+08" $A saving 2 6436341
expect "(2.1) holds in the paper regime"   "-> (2.1) HOLDS"                     $A saving 1 2^1000000000000000 3^630929753571457 --hypothetical
expect "(2.1) sweep: no real triple"       "satisfies (2.1) at 0 of 62"         $A sweep 100000 --no-cross
if [ -x ./abcview ]; then
    d=$(mktemp -d)
    if ./abcview --all "$d" && [ "$(ls "$d"/view-*.png 2>/dev/null | wc -l)" -eq 13 ]; then pass=$((pass + 1)); echo "ok    abcview renders its 13 views headless"
    else fail=$((fail + 1)); echo "FAIL  abcview --all"; fi
    rm -rf "$d"
fi
echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
