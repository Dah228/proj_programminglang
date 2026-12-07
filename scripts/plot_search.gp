# Input: summary.csv from run_experiments.sh. Zero regret is retained on a
# linear axis; shaded min..max bands show spread across seeds, not confidence.
# gnuplot -c scripts/plot_search.gp build/experiments/summary.csv build/search.png
if (ARGC != 2) {
    print "Usage: gnuplot -c scripts/plot_search.gp summary.csv output.png"
    exit error "Expected summary CSV and output path"
}
set datafile separator comma
set terminal pngcairo size 1500,600 enhanced font "Sans,11"
set output ARG2
set multiplot layout 1,3 title "Search comparison | mean regret and min-max range across seeds" font ",15"
set xlabel "Number of objective evaluations"
set ylabel "Known maximum - best measured value"
set grid
set key outside bottom center horizontal
set style fill transparent solid 0.15 noborder
set offsets graph 0.02,0.02,0.06,0.04
set yrange [0:*]
set xtics 1
array methods[4] = ["ucb", "ei", "random", "grid"]
array names[4] = ["UCB", "EI", "Random", "Grid"]
array colors[4] = ["#1b639a", "#c44d42", "#29834a", "#7030a0"]
array objectives[3] = ["parabola", "narrow", "multimodal"]
do for [panel=1:3] {
    objective = objectives[panel]
    set title objective
    stats ARG1 every ::1 using (strcol(1) eq objective ? $3 : 1/0) nooutput
    if (STATS_records < 4) { exit error "Missing function rows in summary CSV" }
    tick_step = STATS_max > 15 ? ceil(STATS_max/10.0) : 1
    set xtics tick_step
    plot for [method=1:4] ARG1 every ::1 \
        using (strcol(1) eq objective && strcol(2) eq methods[method] ? $3 : 1/0):7:8 \
        with filledcurves lc rgb colors[method] notitle, \
        for [method=1:4] ARG1 every ::1 \
        using (strcol(1) eq objective && strcol(2) eq methods[method] ? $3 : 1/0):5 \
        with linespoints lw 2 pt (method+3) ps 0.45 lc rgb colors[method] title names[method]
}
unset multiplot
unset output
