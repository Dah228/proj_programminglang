#!/bin/sh
set -eu
export LC_ALL=C

usage() {
    cat <<'EOF'
Usage: sh scripts/run_experiments.sh OPTIMIZER OUTPUT_DIR BUDGET SEED [SEED ...]
Example: sh scripts/run_experiments.sh ./build/optimizer ./build/experiments 20 0 42 123

Compare grid, random, UCB and EI on parabola, narrow and multimodal in [-2,4].
BUDGET is 1..201, including initial measurements. Seeds are distinct canonical
uint64 decimals (0 is valid). Only random uses the seed; the other strategies
are repeated deterministic baselines, not independent stochastic trials.
UCB/EI: 3 initial points (capped by budget), 201 candidates, RBF scale 0.4,
variance 1, jitter 1e-10, UCB kappa 2, EI xi 0.01.

Outputs (replaced only after every run succeeds):
  trajectories.csv: each measurement, running best, maximum and simple regret
                    regret = known maximum - best measured value so far
  summary.csv: per function/strategy/step mean, sample standard deviation,
               minimum and maximum regret across the supplied seeds
               (standard deviation is 0 for one seed)
  config.csv: experiment settings, seeds and executable checksum
Reproducibility means identical CSV with the same binary and arguments.
EOF
}

fail() { printf 'Error: %s\n' "$*" >&2; exit 1; }
if [ "${1-}" = --help ]; then usage; exit 0; fi
[ "$#" -ge 4 ] || { usage >&2; exit 1; }
optimizer=$1
output_dir=$2
budget=$3
shift 3
[ -f "$optimizer" ] && [ -x "$optimizer" ] || fail 'OPTIMIZER must be an executable file'
case "$optimizer" in /*|./*|../*) ;; *) optimizer=./$optimizer ;; esac
case "$output_dir" in '') fail 'OUTPUT_DIR must not be empty' ;; /*|./*|../*) ;; *) output_dir=./$output_dir ;; esac
case "$budget" in ''|*[!0-9]*|0|0[0-9]*) fail 'BUDGET must be an integer in 1..201' ;; esac
[ "${#budget}" -le 3 ] && [ "$budget" -le 201 ] || fail 'BUDGET must be in 1..201'

seen=' '
for seed do
    case "$seed" in ''|*[!0-9]*|0[0-9]*) fail 'Seeds must be canonical uint64 decimals' ;; esac
    # Prefix forces lexical comparison, preserving all 64 bits in awk.
    awk -v seed="$seed" 'BEGIN {exit !(length(seed)<20 ||
        (length(seed)==20 && "s" seed <= "s18446744073709551615"))}' || fail 'Seed exceeds uint64'
    case "$seen" in *" $seed "*) fail 'Duplicate seed' ;; esac
    seen="$seen$seed "
done

mkdir -p "$output_dir"
work=$(mktemp -d "$output_dir/.experiments.XXXXXXXX")
trap 'rm -rf "$work"' 0
trap 'exit 1' HUP INT TERM
printf '%s\n' 'objective,strategy,seed,seed_used,step,x,value,best_value,maximum_x,maximum_value,regret' > "$work/trajectories.csv"
cat > "$work/config.csv" <<EOF
parameter,value
format_version,1
lower,-2
upper,4
budget,$budget
initial_points,3
candidate_points,201
length_scale,0.4
kernel_variance,1
jitter,1e-10
ucb_kappa,2
ei_xi,0.01
summary_stddev,sample (0 for one run)
seed_policy,random only; deterministic baselines repeated
EOF
cksum < "$optimizer" | awk '{printf "optimizer_cksum,%s\noptimizer_bytes,%s\n", $1,$2}' >> "$work/config.csv"
index=0
for seed do
    index=$((index + 1))
    printf 'seed_%s,%s\n' "$index" "$seed" >> "$work/config.csv"
done

for objective in parabola narrow multimodal; do
    case "$objective" in parabola) maximum_x=1 ;; narrow) maximum_x=0.37 ;; multimodal) maximum_x=0.75 ;; esac
    for strategy in grid random ucb ei; do
        for seed do
            # The separate function keeps this script's seed arguments intact.
            run_optimizer() {
                case "$strategy" in
                    random) set -- --seed "$seed" ;;
                    ucb) set -- --initial-points 3 --candidate-points 201 --length-scale 0.4 --kernel-variance 1 --ucb-kappa 2 ;;
                    ei) set -- --initial-points 3 --candidate-points 201 --length-scale 0.4 --kernel-variance 1 --ei-xi 0.01 ;;
                    grid) set -- ;;
                esac
                "$optimizer" --lower -2 --upper 4 --budget "$budget" \
                    --objective "$objective" --strategy "$strategy" \
                    --observations-csv "$work/observations.csv" "$@"
            }
            if ! run_optimizer > "$work/run.log" 2>&1; then
                cat "$work/run.log" >&2
                fail "Run failed: $objective/$strategy/seed=$seed"
            fi
            awk -F, -v objective="$objective" -v strategy="$strategy" -v seed="$seed" \
                -v maximum_x="$maximum_x" -v budget="$budget" '
                NR==1 {if ($0!="x,value") exit 1; next}
                {if(NF!=2) exit 1; if(NR==2 || $2>best) best=$2;
                 regret=1-best; if(regret<0) exit 1;
                 printf "%s,%s,%s,%d,%d,%s,%s,%.17g,%s,1,%.17g\n",
                    objective,strategy,seed,(strategy=="random"),NR-1,$1,$2,best,maximum_x,regret}
                END {if(NR!=budget+1) exit 1}' "$work/observations.csv" >> "$work/trajectories.csv" \
                || fail 'Invalid observation CSV'
        done
    done
done

# Welford accumulation avoids cancellation in the sample variance. The order
# array preserves input order without depending on awk hash-table iteration.
awk -F, 'BEGIN {print "objective,strategy,step,runs,mean_regret,stddev_regret,min_regret,max_regret"}
    NR==1 {next}
    {key=$1 SUBSEP $2 SUBSEP $5;
     if(!(key in count)) {order[++keys]=key; label[key]=$1 "," $2 "," $5; low[key]=$11; high[key]=$11}
     n=++count[key]; delta=$11-mean[key]; mean[key]+=delta/n;
     m2[key]+=delta*($11-mean[key]);
     if($11<low[key]) low[key]=$11; if($11>high[key]) high[key]=$11}
    END {for(i=1;i<=keys;i++) {key=order[i]; n=count[key];
         variance=n>1?m2[key]/(n-1):0; if(variance<0) variance=0;
         printf "%s,%d,%.17g,%.17g,%.17g,%.17g\n",
            label[key],n,mean[key],sqrt(variance),low[key],high[key]}}' \
    "$work/trajectories.csv" > "$work/summary.csv"

for csv in trajectories summary config; do
    mv "$work/$csv.csv" "$output_dir/$csv.csv"
done
printf 'Experiments complete: %s (12 strategies/functions, %s seeds, budget %s)\n' "$output_dir" "$#" "$budget"
