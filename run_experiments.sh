#!/usr/bin/env bash
# run_experiments.sh - 5 deneyi sırayla çalıştırır (her biri 60 sn, toplam ~5 dk)
# Kullanım: bash run_experiments.sh [deney_numaraları]   örn: bash run_experiments.sh 1 3
# Çıktılar: docs/results.csv, output/deneyN_cikti.txt, output/deneyN.log, docs/terminal_ciktisi.txt
set -u
cd "$(dirname "$0")" || exit 1

make > /dev/null || { echo "Derleme başarısız"; exit 1; }

EXPS=("$@")
[ ${#EXPS[@]} -eq 0 ] && EXPS=(1 2 3 4 5)

mkdir -p output docs
rm -f docs/results.csv
: > docs/terminal_ciktisi.txt

for n in "${EXPS[@]}"; do
    cfg="configs/deney$n.txt"
    [ -f "$cfg" ] || { echo "$cfg bulunamadı"; continue; }

    echo "=== Deney $n başlıyor ($(grep '^t:' "$cfg" | head -1)) ==="
    ./simulator -o docs/results.csv "$cfg" > "output/deney${n}_cikti.txt" 2>&1
    cp simulator.log "output/deney$n.log"

    # Rapor/teslim için kısaltılmış terminal çıktısı: ilk 25 + son 45 satır
    {
        echo "################ Deney $n ($cfg) ################"
        head -25 "output/deney${n}_cikti.txt"
        echo "   ..."
        tail -45 "output/deney${n}_cikti.txt"
        echo
    } >> docs/terminal_ciktisi.txt
done

echo
echo "===== SONUÇLAR (docs/results.csv) ====="
column -s, -t docs/results.csv 2>/dev/null || cat docs/results.csv
