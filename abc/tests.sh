#!/bin/sh
# tests.sh — checks for abcdemo against values that are known independently.
# Run with `make check`.
set -u
B=./abcdemo
fail=0
ok()  { printf '  ok    %s\n' "$1"; }
bad() { printf '  FAIL  %s\n' "$1"; fail=1; }
has() { if printf '%s' "$2" | grep -q -- "$3"; then ok "$1"; else bad "$1"; fi; }

t=$($B triple 2 6436341)
has "2 + 3^10*109 = 23^5 factors"            "$t" "c = 6436343  *= 23^5"
has "rad(abc) = 15042"                       "$t" "rad(abc) = 15042"
has "quality 1.629912 (Reyssat's triple)"    "$t" "quality q = H/R  = 1.629912"
has "net saving equals (R-H)/2"              "$t" "net  = inf - fin  = -3.0294   ~  (R - H)/2 + O(1) = -3.0294"
has "E-grouping bound holds"                 "$t" "ok$"

t=$($B triple 1 8)
has "1 + 8 = 9: rad = 6, q = 1.2263"         "$t" "quality q = H/R  = 1.226294"
t=$($B triple 4 6 2>&1); has "non-coprime input refused" "$t" "must be coprime"

t=$($B search 10000 --json --top 3)
has "search: best q below 10^4 is 1 + 4374 = 4375" "$t" '"a": 1, "b": 4374, "c": 4375, "rad": 210, "q": 1.567887'
has "search: 121 abc hits with c <= 10^4"          "$t" '"hits_q_gt_1": 121'
t=$($B search 1000 --q 1 --top 1000 --json)
has "search: 31 abc hits with c <= 1000"           "$t" '"hits_q_gt_1": 31'

t=$($B family 5)
has "family: v2(3^32 - 1) = 7"               "$t" "    5     32         7"
if printf '%s' "$t" | grep -q '!!'; then bad "family: valuations as predicted"; else ok "family: valuations as predicted"; fi

for ps in "2 4" "2 6" "3 2" "3 4" "5 3" "7 2" "11 2"; do
  t=$($B witt $ps)
  has "witt: Z/p^s = W_s(F_p) for p s = $ps" "$t" "bijective ring map .*: yes"
done
t=$($B witt 2 2 3); has "witt: -1 = (1, 1) in W_2(F_2)" "$t" "3 -> (1, 1)"

t=$($B frey 2 6436341)
has "frey: ord_3(q) = 20"                    "$t" "   3        10          20"
t=$($B tour 2 6436341 --no-pause)
has "tour runs to the summary"               "$t" "== summary"

if [ $fail -eq 0 ]; then echo "all tests passed"; else echo "some tests FAILED"; exit 1; fi
