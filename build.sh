#!/bin/sh
set -eu

usage() {
    printf 'Usage: %s [--demo | --lib | --experiment | --report]\n' "$0"
    printf '  --demo  Build and run the example (default)\n'
    printf '  --lib   Build only the library\n'
    printf '  --experiment  Run the experiment and write results/\n'
    printf '  --report  Generate the report from existing results/\n'
}

if [ "$#" -gt 1 ]; then
    usage >&2
    exit 2
fi

case "${1-}" in
    ''|--demo) mode=demo; build_demo=ON; target=bufcache_demo ;;
    --lib) mode=lib; build_demo=OFF; target=bufcache ;;
    --experiment) mode=experiment; build_demo=OFF; target=cache_experiment ;;
    --report) mode=report ;;
    -h|--help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
esac

project_dir=$(CDPATH= cd "$(dirname "$0")" && pwd)
if [ "$mode" = report ]; then
    exec python3 -B "$project_dir/result_processing/process_results.py"
fi

build_dir="$project_dir/build/$mode"

mkdir -p "$build_dir"
cd "$build_dir"
cmake "$project_dir" -DCMAKE_BUILD_TYPE=Release -DBUFCACHE_BUILD_DEMO="$build_demo"
cmake --build . --config Release --target "$target"

case "$mode" in
    demo) exec ./bufcache_demo ;;
    experiment) exec ./cache_experiment "$project_dir/results" ;;
esac
