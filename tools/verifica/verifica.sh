#!/bin/bash
# Confronta il gioco in C con l'originale: wsl bash tools/verifica/verifica.sh ROM_48K [giri]
# L'originale (manicminer.sna e .sld) e' in ../../asm/ZXSPECTRUM-MANIC, o nella cartella indicata da ORIGINALE
# Le prove sono indipendenti e girano insieme, lasciando liberi due processori.
export TEMPI=1
rom=$(realpath "$1") turns=${2:-20000} dir=$(mktemp -d)
cd "$(dirname "$0")/../.." || exit 1
original=${ORIGINALE:-../../asm/ZXSPECTRUM-MANIC}
trap 'rm -rf "$dir"' EXIT
gcc -O2 -c -o "$dir/z80.o" tools/verifica/z80.c || exit 1
gcc -O2 -g -std=gnu23 -Wall -Wextra -fsanitize=address,undefined -DCONFRONTO -DTASTIERA -o "$dir/confronta" \
	tools/verifica/confronta.c "$dir/z80.o" src/{game,willy,guards,items,graphics,screens,sound,spectrum}.c || exit 1
cd "$original" || exit 1
jobs=$(( $(nproc) > 3 ? $(nproc) - 2 : 1 )) part=$((turns / 5))
for seed in $(seq 1 20); do echo "$part $seed 0"; done > "$dir/prove"                        # 4 volte "giri" con spostamenti casuali
for seed in $(seq 1 10); do echo "$part $seed 1"; echo "$((part / 2)) $seed 2"; done >> "$dir/prove"
xargs -a "$dir/prove" -P "$jobs" -I{} sh -c '"$1" "$2" $3 > "$4/$(echo $3 | tr " " -)" 2>&1' _ "$dir/confronta" "$rom" {} "$dir"
result=$?
grep -hv '^[VL]' "$dir"/*-*
echo "Velocita': interrupt per giro nell'originale e in C, per caverna (prove con giocate casuali)"
cat "$dir"/*-0 | awk '$1 == "V" { n[$2] += $3; a[$2] += $4; b[$2] += $5; N += $3; A += $4; B += $5 }
	END { for (i = 0; i < 20; i++) if (n[i]) printf "  caverna %2d: %.2f %.2f (%+.1f%%), %d giri\n", i, a[i] / n[i], b[i] / n[i], (b[i] / a[i] - 1) * 100, n[i]
	      printf "  tutte: %+.1f%%\n", (B / A - 1) * 100 }'
echo "Sequenze lunghe: interrupt nell'originale e in C"
cat "$dir"/*-* | awk '$1 == "L" { n[$2]++; a[$2] += $3; b[$2] += $4 }
	END { split("caverna completata,titolo,fine partita,vittoria,vita persa", name, ",")
	      for (i = 0; i < 5; i++) if (n[i]) printf "  %s: %.0f %.0f (%d volte)\n", name[i + 1], a[i] / n[i], b[i] / n[i], n[i] }'
exit $result
