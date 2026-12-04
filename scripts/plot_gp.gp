# Example:
# ./build/optimizer --lower -2 --upper 4 --budget 5 --length-scale 1.5 \
#   --prediction-csv build/prediction.csv --observations-csv build/observations.csv
# gnuplot -c scripts/plot_gp.gp build/prediction.csv build/observations.csv build/gp.png
if (ARGC != 3) {
    print "Usage: gnuplot -c scripts/plot_gp.gp prediction.csv observations.csv output.png"
    exit error "Expected three file paths"
}
set terminal pngcairo size 1100,650 enhanced font "Sans,12"
set output ARG3
set datafile separator comma
set title "Gaussian process with an RBF kernel"
set xlabel "x"
set ylabel "f(x)"
set key top left
set grid
set offsets graph 0.02,0.02,0.05,0.05
set style fill transparent solid 0.25 noborder
plot ARG1 every ::1 using 1:($2-2*$3):($2+2*$3) with filledcurves \
         lc rgb "#80b9e6" title "Mean +/- 2 standard deviations", \
     ARG1 every ::1 using 1:2 with lines lw 2 lc rgb "#1b639a" title "GP mean", \
     ARG2 every ::1 using 1:2 with points pt 7 ps 1.2 lc rgb "#c44d42" title "Observations"
unset output
