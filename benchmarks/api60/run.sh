set -euo pipefail
cd "$(dirname "$0")"
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
bash build.sh "$d"
git -C ../.. archive 2.4.1 |tar -xC "$d"
cmake -S "$d" -B "$d/b" -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DMUNK2D_ENABLE_LTO=OFF -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$d/b" -j4 --target chipmunk_static >/dev/null
cc -O3 examples.c -I"$d/include" "$d/b/src/libchipmunk.a" "$d/world.so" -lm -pthread -o "$d/test"
"$d/test"
python3 examples.py "$d/world.so"
