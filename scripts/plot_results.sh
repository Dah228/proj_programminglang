#!/bin/sh
set -eu
export LC_ALL=C
if [ "$#" -lt 4 ] || [ "$#" -gt 6 ]; then
    printf 'Usage: sh scripts/plot_results.sh prediction.csv observations.csv summary.csv OUTPUT_DIR [ucb|ei [kappa|xi]]\n' >&2
    exit 1
fi
prediction=$1
observations=$2
summary=$3
output=$4
strategy=${5-ucb}
exploration=${6-}
case "$output" in '') exit 1 ;; /*|./*|../*) ;; *) output=./$output ;; esac
scripts=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$output"
if [ -n "$exploration" ]; then
    "${GNUPLOT:-gnuplot}" -c "$scripts/plot_gp.gp" "$prediction" "$observations" "$output/gp.png" "$strategy" "$exploration"
else
    "${GNUPLOT:-gnuplot}" -c "$scripts/plot_gp.gp" "$prediction" "$observations" "$output/gp.png" "$strategy"
fi
"${GNUPLOT:-gnuplot}" -c "$scripts/plot_search.gp" "$summary" "$output/search.png"
printf 'Plots saved: %s/gp.png and %s/search.png\n' "$output" "$output"
