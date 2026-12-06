#!/bin/sh
set -eu
export LC_ALL=C
runner=$1
optimizer=$2
output=$3
mkdir -p "$output"
first="$output/first results"
second="$output/second results"
sh "$runner" "$optimizer" "$first" 7 0 42 18446744073709551615
sh "$runner" "$optimizer" "$second" 7 0 42 18446744073709551615
for csv in trajectories summary config; do
    cmp "$first/$csv.csv" "$second/$csv.csv"
done

# Independently reconstruct values, running best, regret and summary statistics
# from measured points; do not use the exported best or regret as the oracle.
awk -F, '
function fail(message) {print message > "/dev/stderr"; bad=1; exit 1}
function abs(x) {return x<0?-x:x}
function near(a,b) {return abs(a-b)<=1e-11*(1+abs(b))}
function gaussian(x,center,width) {return exp(-0.5*((x-center)/width)^2)}
function value(name,x, a,b,c) {
    if(name=="parabola") return 1-(x-1)^2;
    if(name=="narrow") return gaussian(x,0.37,0.05);
    a=0.8*gaussian(x,-1.5,0.3); b=gaussian(x,0.75,0.2); c=0.9*gaussian(x,2.5,0.4);
    return a>b?(a>c?a:c):(b>c?b:c)
}
FNR==1 {next}
NR==FNR {
    if(NF!=11 || $1!~/^(parabola|narrow|multimodal)$/ || $2!~/^(grid|random|ucb|ei)$/)
        fail("Invalid trajectory schema");
    if($3!="0" && $3!="42" && "s" $3!="s18446744073709551615") fail("Seed was truncated");
    run=$1 SUBSEP $2 SUBSEP "s" $3;
    if($5!=++steps[run] || $5>7 || $6 < -2 || $6 > 4) fail("Wrong step or bounds");
    expected=value($1,$6);
    if($5==1 || expected>best[run]) best[run]=expected;
    maximum_x=$1=="parabola"?1:($1=="narrow"?0.37:0.75);
    if(!near($7,expected) || !near($8,best[run]) || !near($9,maximum_x) || $10!=1 ||
       !near($11,1-best[run]) || $11<0 || $4!=($2=="random")) fail("Wrong trajectory value");
    key=$1 SUBSEP $2 SUBSEP $5; n=++count[key]; regrets[key,n]=1-best[run];
    if($2=="grid" && !near($6,-2+($5-1))) fail("Wrong grid measurement");
    if($2!="random") {
        if(n==1) {baseline_x[key]=$6; baseline_value[key]=$7}
        else if($6!=baseline_x[key] || $7!=baseline_value[key]) fail("Deterministic baseline changed")
    } else {
        if(n==1) random_x[key]=$6;
        else if($6!=random_x[key]) random_changed=1
    }
    rows++; next
}
{
    if(NF!=8) fail("Invalid summary schema");
    key=$1 SUBSEP $2 SUBSEP $3;
    if(seen[key]++ || count[key]!=3 || $4!=3) fail("Wrong summary run count");
    sum=0; low=regrets[key,1]; high=low;
    for(i=1;i<=3;i++) {r=regrets[key,i]; sum+=r; if(r<low) low=r; if(r>high) high=r}
    mean=sum/3; variance=0;
    for(i=1;i<=3;i++) variance+=(regrets[key,i]-mean)^2/2;
    if(!near($5,mean) || !near($6,sqrt(variance)) || !near($7,low) || !near($8,high))
        fail("Incorrect summary statistics");
    summaries++
}
END {
    if(bad) exit 1;
    if(rows!=252 || summaries!=84 || !random_changed) fail("Missing experiment runs");
    for(run in steps) if(steps[run]!=7) fail("Unequal budgets")
}' "$first/trajectories.csv" "$first/summary.csv"

sh "$runner" "$optimizer" "$output/single" 1 0
awk -F, 'NR>1 {if($4!=1 || $6!=0 || $5!=$7 || $5!=$8) exit 1; n++}
    END {if(n!=12) exit 1}' "$output/single/summary.csv"

for budget in 0 -1 1.5 202 01; do
    if sh "$runner" "$optimizer" "$output/invalid" "$budget" 0 > "$output/error.log" 2>&1; then
        printf 'Accepted invalid budget: %s\n' "$budget" >&2; exit 1
    fi
done
for seed in -1 1.5 01 18446744073709551616 ''; do
    if sh "$runner" "$optimizer" "$output/invalid" 7 "$seed" > "$output/error.log" 2>&1; then
        printf 'Accepted invalid seed: %s\n' "$seed" >&2; exit 1
    fi
done
if sh "$runner" "$optimizer" "$output/invalid" 7 42 42 > "$output/error.log" 2>&1; then
    printf 'Accepted duplicate seeds\n' >&2; exit 1
fi
if sh "$runner" "$optimizer" "$output/invalid" 7 > "$output/error.log" 2>&1; then
    printf 'Accepted missing seeds\n' >&2; exit 1
fi

# A failure after starting an experiment must preserve previous final CSVs.
printf '#!/bin/sh\nexit 1\n' > "$output/failing-optimizer"
chmod +x "$output/failing-optimizer"
if sh "$runner" "$output/failing-optimizer" "$first" 7 0 > "$output/error.log" 2>&1; then
    printf 'Ignored optimizer failure\n' >&2; exit 1
fi
for csv in trajectories summary config; do
    cmp "$first/$csv.csv" "$second/$csv.csv"
done
