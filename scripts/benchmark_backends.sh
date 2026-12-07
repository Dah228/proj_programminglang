#!/bin/sh
set -eu
export LC_ALL=C

if [ "$#" -ne 1 ]; then
    printf 'Usage: sh scripts/benchmark_backends.sh OUTPUT_DIR\nRequires GCC, Clang, NASM, CMake and CTest; optional gnuplot enables rendering tests.\nEnvironment: CMAKE, CTEST, GCC, CLANG, GNUPLOT, JOBS.\n' >&2
    exit 1
fi
source_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
case "$1" in '') exit 1 ;; /*|./*|../*) output=$1 ;; *) output=./$1 ;; esac
mkdir -p "$output"
output=$(CDPATH= cd -- "$output" && pwd)
cmake=${CMAKE:-cmake}
ctest=${CTEST:-ctest}
gcc=${GCC:-gcc}
clang=${CLANG:-clang}
jobs=${JOBS:-2}
for tool in "$cmake" "$ctest" "$gcc" "$clang" nasm; do
    command -v "$tool" > /dev/null || { printf 'Missing tool: %s\n' "$tool" >&2; exit 1; }
done
release_flags='-O3 -DNDEBUG'
asan_flags='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie'
export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
{
    printf 'UTC: '; date -u '+%Y-%m-%dT%H:%M:%SZ'
    uname -smr
    lscpu | awk -F: '/^Model name:|^CPU\(s\):|^Thread\(s\) per core:|^Core\(s\) per socket:/ {print}'
    "$gcc" --version | head -1
    "$clang" --version | head -1
    "$cmake" --version | head -1
    nasm -v
    printf 'Release C flags: %s\nRelease LTO: OFF\nASan/UBSan C flags: %s\nASan linker flags: -fsanitize=address,undefined -no-pie\n' "$release_flags" "$asan_flags"
    printf 'ASAN_OPTIONS=%s\nUBSAN_OPTIONS=%s\n' "$ASAN_OPTIONS" "$UBSAN_OPTIONS"
    printf 'CLOCK_MONOTONIC; 7 samples; median/min/max; no CPU pinning. Timed configurations run serially.\n'
    printf 'dot_257: 200000 calls/sample; dot_4096: 20000; 32 warmup calls.\n'
    printf 'GP: 24 fixed observations; RBF (scale=0.4 variance=1 jitter=1e-10); 401 predictions in [-2,4].\n'
    printf 'GP time includes fit, prediction, allocation/free and checksum over all predictions; 20 iterations/sample; 3 warmups.\n'
    printf 'Timing excludes input generation, accuracy CSV, compilation and tests. No fast-math or native CPU flags.\n'
    printf 'C uses compiler optimization, including any permitted automatic vectorization.\n'
    printf 'ASan does not instrument NASM loads; the dot guard-page test additionally checks assembly overreads.\n'
} > "$output/environment.txt"
(cd "$source_dir"; cksum CMakeLists.txt benchmarks/benchmark.c scripts/benchmark_backends.sh \
    tests/test_allocation_failures.c include/*.h src/*.c src/*.asm) > "$output/source-checksums.txt"
printf 'compiler,backend,workload,sample,iterations,seconds,ns_per_iteration,checksum\n' > "$output/samples.csv"
printf 'compiler,backend,workload,median_ns,min_ns,max_ns\n' > "$output/timings.csv"
printf 'compiler,backend,max_dot_abs,max_mean_abs,max_stddev_abs\n' > "$output/accuracy.csv"
printf 'compiler,backend,mode,status\n' > "$output/validation.csv"

configure() {
    "$cmake" -S "$source_dir" -B "$build" -DCMAKE_C_COMPILER="$compiler" \
        -DDOT_BACKEND="$backend" -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE="$mode" \
        -DCMAKE_C_FLAGS= -DCMAKE_C_FLAGS_RELEASE="$release_flags" \
        -DCMAKE_C_FLAGS_DEBUG="$asan_flags" -DCMAKE_EXE_LINKER_FLAGS="$link_flags" \
        -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF ${GNUPLOT:+"-DGNUPLOT_EXECUTABLE=$GNUPLOT"}
}
for family in gcc clang; do
    if [ "$family" = gcc ]; then compiler=$gcc; else compiler=$clang; fi
    for backend in C SSE2; do
        printf 'Validating and measuring %s/%s Release\n' "$family" "$backend"
        mode=Release
        link_flags=
        build="$output/release-$family-$backend"
        configure > "$build-configure.log" 2>&1
        "$cmake" --build "$build" -j "$jobs" > "$build-build.log" 2>&1
        "$ctest" --test-dir "$build" --output-on-failure > "$build-tests.log" 2>&1 || { cat "$build-tests.log" >&2; exit 1; }
        printf '%s,%s,Release,PASS\n' "$family" "$backend" >> "$output/validation.csv"
        "$build/benchmark_backends" "$build-accuracy.csv" > "$build-samples.csv"
        awk -v family="$family" -v backend="$backend" 'NR>1 {print family "," backend "," $0}' \
            "$build-samples.csv" >> "$output/samples.csv"
        reference="$output/release-gcc-C-accuracy.csv"
        awk -F, -v family="$family" -v backend="$backend" '
            function abs(x) {return x<0?-x:x}
            FNR==1 {next}
            NR==FNR {key=$1 SUBSEP $2; x[key]=$3; v[key]=$4; s[key]=$5; count++; next}
            {key=$1 SUBSEP $2; rows++;
             if(!(key in v) || $3!=x[key]) {bad=1; next}
             error=abs($4-v[key]); sd_error=abs($5-s[key]);
             if($1=="dot") {if(error>dot) dot=error; if(error>1e-10*(1+abs(v[key]))) bad=1}
             else {if(error>mean) mean=error; if(sd_error>sd) sd=sd_error;
                   if(error>1e-9*(1+abs(v[key])) || sd_error>1e-7) bad=1}}
            END {if(bad || rows!=count || rows!=403) exit 1;
                 printf "%s,%s,%.17g,%.17g,%.17g\n",family,backend,dot+0,mean+0,sd+0}' \
            "$reference" "$build-accuracy.csv" >> "$output/accuracy.csv"
        for workload in dot_257 dot_4096 gp_fit_predict_24x401; do
            awk -F, -v workload="$workload" '$1==workload {if($5<=0) exit 1; print $5; n++}
                END {if(n!=7) exit 1}' "$build-samples.csv" > "$output/unsorted-times.txt"
            sort -g "$output/unsorted-times.txt" > "$output/sorted-times.txt"
            awk -v family="$family" -v backend="$backend" -v workload="$workload" '
                NR==1 {low=$1} NR==4 {median=$1} {high=$1}
                END {printf "%s,%s,%s,%.17g,%.17g,%.17g\n",family,backend,workload,median,low,high}' \
                "$output/sorted-times.txt" >> "$output/timings.csv"
        done

        printf 'Validating %s/%s AddressSanitizer + UndefinedBehaviorSanitizer\n' "$family" "$backend"
        mode=Debug
        link_flags='-fsanitize=address,undefined -no-pie'
        build="$output/asan-$family-$backend"
        configure > "$build-configure.log" 2>&1
        "$cmake" --build "$build" -j "$jobs" > "$build-build.log" 2>&1
        "$ctest" --test-dir "$build" --output-on-failure > "$build-tests.log" 2>&1 || { cat "$build-tests.log" >&2; exit 1; }
        for strategy in grid random ucb ei; do
            if [ "$strategy" = random ]; then set -- --seed 42; else set --; fi
            "$build/optimizer" --lower -2 --upper 4 --budget 8 --strategy "$strategy" \
                --objective multimodal --prediction-csv "$build-$strategy.csv" "$@" > "$build-$strategy.log"
        done
        printf '%s,%s,ASan+UBSan,PASS\n' "$family" "$backend" >> "$output/validation.csv"
    done
done
rm -f "$output/unsorted-times.txt" "$output/sorted-times.txt"
{
    printf 'C / SSE2 benchmark and memory validation\n\n'
    cat "$output/environment.txt"
    printf '\nMedian timings (ns/iteration; raw 7 samples in samples.csv)\n'
    cat "$output/timings.csv"
    printf '\nSpeedup = C median / SSE2 median (>1 means SSE2 is faster)\n'
    awk -F, 'NR>1 {key=$1 SUBSEP $3; if($2=="C") scalar[key]=$4;
        else printf "%s %s: %.3fx\n",$1,$3,scalar[key]/$4}' "$output/timings.csv"
    printf '\nMaximum absolute differences versus GCC/C on identical inputs\n'
    cat "$output/accuracy.csv"
    printf '\nValidation (full CTest plus ASan quick benchmark and four CLI strategies)\n'
    cat "$output/validation.csv"
    printf '\nTimings are observations on this host, not a guarantee of speedup elsewhere.\n'
} > "$output/report.txt"
cat "$output/report.txt"
