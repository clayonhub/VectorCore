set -eu
build="/tmp/sanitized-$1"
cmake -S engine -B "$build" -DSERVER=OFF -DCMAKE_CXX_FLAGS="-fsanitize=$1 -fno-omit-frame-pointer -fno-pie -no-pie"
cmake --build "$build"
ctest --test-dir "$build" --output-on-failure
