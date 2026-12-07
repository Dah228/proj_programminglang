#!/bin/sh
set -eu
export LC_ALL=C
optimizer=$1
scripts=$2
gnuplot=$3
output=$4
mkdir -p "$output"

check_png() {
    signature=$(od -An -tx1 -N8 "$1" | tr -d ' \n')
    [ "$signature" = 89504e470d0a1a0a ] && [ "$(wc -c < "$1")" -gt 1000 ]
}

# The plot proposes, but does not measure, the same next candidate that a real
# optimizer run measures on its following step, for both acquisitions.
for objective in parabola narrow multimodal; do
    for strategy in ucb ei; do
        exploration=2
        if [ "$strategy" = ei ]; then exploration=0.01; fi
        for budget in 6 7; do
            extra() {
                if [ "$strategy" = ei ]; then set -- --ei-xi "$exploration"; else set -- --ucb-kappa "$exploration"; fi
                "$optimizer" --lower -2 --upper 4 --budget "$budget" \
                    --strategy "$strategy" --objective "$objective" --length-scale 0.4 \
                    --prediction-csv "$output/prediction-$budget.csv" \
                    --observations-csv "$output/observations-$budget.csv" "$@" > "$output/run.log"
            }
            extra
        done
        "$gnuplot" -c "$scripts/plot_gp.gp" "$output/prediction-6.csv" \
            "$output/observations-6.csv" "$output/$objective-$strategy.png" \
            "$strategy" "$exploration" > "$output/next.txt"
        awk -F '[=,]' 'NR==FNR {if($1=="next_x") {next_x=$2; found=1}; next}
            FNR>1 {last=$1}
            END {difference=next_x-last; if(difference<0) difference=-difference;
                 if(!found || difference>1e-12) exit 1}' "$output/next.txt" "$output/observations-7.csv"
        check_png "$output/$objective-$strategy.png"
    done
done

# Known zero-uncertainty EI limit, exact ties and exclusion of measured points.
printf 'x,mean,stddev\n-1,2,0\n0,100,0\n1,2,0\n' > "$output/synthetic.csv"
printf 'x,value\n0,1\n' > "$output/measured.csv"
"$gnuplot" -c "$scripts/plot_gp.gp" "$output/synthetic.csv" "$output/measured.csv" \
    "$output/synthetic.png" ei 0 > "$output/next.txt"
awk -F= '$1=="next_x" {if($2!=-1) exit 1; x=1}
    $1=="next_score" {if($2!=1) exit 1; score=1}
    END {if(!x || !score) exit 1}' "$output/next.txt"

# The existing three-path invocation continues to work (default UCB).
"$gnuplot" -c "$scripts/plot_gp.gp" "$output/synthetic.csv" "$output/measured.csv" \
    "$output/default.png" > "$output/next.txt"
check_png "$output/default.png"
printf 'x,value\n-1,2\n0,100\n1,2\n' > "$output/all-measured.csv"
"$gnuplot" -c "$scripts/plot_gp.gp" "$output/synthetic.csv" "$output/all-measured.csv" \
    "$output/exhausted.png" > "$output/next.txt"
if [ -s "$output/next.txt" ]; then exit 1; fi
check_png "$output/exhausted.png"

printf 'x,mean,stddev\n0,100,0\n1e-14,2,0\n' > "$output/nearby.csv"
"$gnuplot" -c "$scripts/plot_gp.gp" "$output/nearby.csv" "$output/measured.csv" \
    "$output/nearby.png" ei 0 > "$output/next.txt"
awk -F= '$1=="next_x" {if($2<=0 || $2>2e-14) exit 1; found=1}
    END {if(!found) exit 1}' "$output/next.txt"

sh "$scripts/run_experiments.sh" "$optimizer" "$output/experiments" 7 0 42
GNUPLOT="$gnuplot" sh "$scripts/plot_results.sh" "$output/prediction-6.csv" \
    "$output/observations-6.csv" "$output/experiments/summary.csv" "$output/combined plots" ei 0.01
check_png "$output/combined plots/gp.png"
check_png "$output/combined plots/search.png"

if "$gnuplot" -c "$scripts/plot_gp.gp" "$output/synthetic.csv" "$output/measured.csv" \
    "$output/invalid.png" random > "$output/error.log" 2>&1; then exit 1; fi
if "$gnuplot" -c "$scripts/plot_gp.gp" "$output/synthetic.csv" "$output/measured.csv" \
    "$output/invalid.png" ucb -1 > "$output/error.log" 2>&1; then exit 1; fi
