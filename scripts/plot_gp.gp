# Example:
# ./build/optimizer --lower -2 --upper 4 --budget 5 --length-scale 1.5 \
#   --prediction-csv build/prediction.csv --observations-csv build/observations.csv
# gnuplot -c scripts/plot_gp.gp build/prediction.csv build/observations.csv build/gp.png ucb 2
# Optional strategy: ucb (default, kappa=2) or ei (default xi=0).
# The unmeasured proposal maximizes acquisition on the supplied prediction grid,
# with leftmost ties. To match the optimizer, use the same candidate/prediction
# grids, GP parameters and acquisition parameter, after initialization completes.
# Its plotted height is the predicted mean, not a measured objective value.
if (ARGC < 3 || ARGC > 5) {
    print "Usage: gnuplot -c scripts/plot_gp.gp prediction.csv observations.csv output.png [ucb|ei [kappa|xi]]"
    exit error "Expected three paths and optional acquisition settings"
}
strategy = ARGC >= 4 ? ARG4 : "ucb"
if (strategy ne "ucb" && strategy ne "ei") { exit error "Strategy must be ucb or ei" }
exploration = ARGC >= 5 ? real(ARG5) : (strategy eq "ucb" ? 2.0 : 0.0)
if (!(exploration >= 0) || exploration > 1e300) { exit error "Invalid acquisition parameter" }
set datafile separator comma
max2(a,b) = a>b ? a : b
stats ARG2 every ::1 using 2 nooutput
if (STATS_records < 1) { exit error "No observations" }
best_observed = STATS_max
observation_count = STATS_records
array observed[observation_count]
observation_index = 0
stats ARG2 every ::1 using (observed[(observation_index=observation_index+1)]=$1) nooutput
# CSV writers preserve doubles with 17 digits; exact equality excludes only
# measured coordinates, including when distinct candidates are very close.
used(x) = (sum [j=1:observation_count] (x == observed[j] ? 1 : 0)) > 0
phi(z) = exp(-0.5*z*z)/sqrt(2*pi)
Phi(z) = 0.5*erfc(-z/sqrt(2.0))
improvement(m) = m-best_observed-exploration
ei(m,s) = s == 0 ? max2(improvement(m),0) : max2(improvement(m)*Phi(improvement(m)/s)+s*phi(improvement(m)/s),0)
score(m,s) = strategy eq "ucb" ? m+exploration*s : ei(m,s)
found = 0
best_score = -1e300
next_x = 0.0
next_mean = 0.0
record(x,m,s) = (candidate_score=score(m,s), \
    (!used(x) && (!found || candidate_score>best_score) ? \
        (found=1,best_score=candidate_score,next_x=x,next_mean=m) : 0), m)
stats ARG1 every ::1 using (record($1,$2,$3)) nooutput
if (STATS_records < 1) { exit error "No predictions" }

set terminal pngcairo size 1100,650 enhanced font "Sans,12"
set output ARG3
set title sprintf("Gaussian process | next %s proposal on prediction grid", (strategy eq "ucb" ? "UCB" : "EI"))
set xlabel "x"
set ylabel "f(x)"
set key top left
set grid
set offsets graph 0.02,0.02,0.05,0.05
set style fill transparent solid 0.25 noborder
if (found) {
    set arrow 1 from first next_x, graph 0 to first next_x, graph 1 nohead dt 2 lw 1.5 lc rgb "#7030a0"
    set print "-"
    print sprintf("next_x=%.17g\nnext_mean=%.17g\nnext_score=%.17g", next_x,next_mean,best_score)
    unset print
} else {
    set label 1 "No unmeasured prediction-grid points remain" at graph 0.02,0.05
}
$next << EOD
0
EOD
plot ARG1 every ::1 using 1:($2-2*$3):($2+2*$3) with filledcurves \
         lc rgb "#80b9e6" title "Mean +/- 2 standard deviations", \
     ARG1 every ::1 using 1:2 with lines lw 2 lc rgb "#1b639a" title "GP mean", \
     ARG2 every ::1 using 1:2 with points pt 7 ps 1.2 lc rgb "#c44d42" title "Observations", \
     $next using (found ? next_x : 1/0):(next_mean) with points pt 13 ps 1.8 \
         lc rgb "#7030a0" title (found ? "Next proposal (predicted mean)" : "")
unset output
