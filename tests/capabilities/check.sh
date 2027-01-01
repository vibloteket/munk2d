#!/usr/bin/env bash
# SCRIPT_JDOC: Verify #44 strict outcomes or pinned x86 reference and isolate deviations.
set -euo pipefail
cd "$(dirname "$0")/../.."
mode=${1:?usage: check.sh --strict/--reference/--isolate PYMUNK_DIR PYTHON}
p=$(realpath "${2:?Pymunk source with in-place build}")
py=$(command -v "${3:?Python executable}")
[[ $py == /* ]] || py=$PWD/$py
d=$PWD/tests/capabilities
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
export PYTHONDONTWRITEBYTECODE=1
native() {
    cc -std=gnu99 -Wall -Wextra -Werror -Iinclude "$d/decision.c" "$@" build/src/libchipmunk.a -lm -pthread -o "$t/probe"
}
run() {
    local label=$1 rc=0; shift
    "$@" >"$t/$label" 2>"$t/err" || rc=$?
    cat "$t/$label"; cat "$t/err" >&2
    if [[ -s $t/err || $rc -gt 1 ]]; then exit 2; fi
    echo "exit=$rc" | tee -a "$t/$label"
}
case "$mode" in --reference|--strict|--isolate) ;; *) exit 2;; esac
native
run c "$t/probe"
run py env PYTHONPATH="$p" "$py" "$d/decision.py"
if [[ $mode == --strict ]]; then
    grep -qx 'exit=0' "$t/c" && grep -qx 'exit=0' "$t/py" || exit 1
    grep -q '^solver=0 checked' "$t/c" && grep -q '^BASELINE checked' "$t/py" || exit 2
    exit 0
fi
diff -u "$d/reference.txt" <(cat "$t/c" "$t/py")
if [[ $mode == --reference ]]; then exit 0; fi
# Only disposable copies below. Pymunk and its pinned engine sources must be present.
cmp src/cpSpace.c "$p/Munk2D/src/cpSpace.c"
mkdir "$t/engine"
cp -r "$p"/{pymunk,pymunk_cffi,Munk2D,pyproject.toml,README.rst,LICENSE.txt,setup.py} "$t/engine/"
rm -f "$t/engine/pymunk/"_chipmunk*.so
sed -i '/handlers\[i\]->separateFunc(arb, context->space/ {i\
                if(i%2) arb->swapped = !arb->swapped;
a\
                if(i%2) arb->swapped = !arb->swapped;
}' "$t/engine/Munk2D/src/cpSpace.c"
cc -std=gnu99 -DNDEBUG -O3 -ffp-contract=off -Iinclude -Isrc -DCP_AVX2_CONTACT_SOLVER=1 \
   -c "$t/engine/Munk2D/src/cpSpace.c" -o "$t/space.o"
native "$t/space.o"
run native_orientation "$t/probe"
sed '/^FAIL/d;s/exit=1/exit=0/' "$t/c" | diff -u - "$t/native_orientation"
(cd "$t/engine"; "$py" setup.py build_ext --inplace >"$t/build.log" 2>&1) || { tail -20 "$t/build.log"; exit 2; }
for variant in orientation points veto combined; do
    echo "--- $variant ---"
    dir=$t/$variant-src
    mkdir "$dir"
    if [[ $variant == orientation || $variant == combined ]]; then
        cp -r "$t/engine/pymunk" "$dir/"
    else
        cp -r "$p/pymunk" "$dir/"
    fi
    find "$dir" -type d -name __pycache__ -prune -exec rm -r {} +
    if [[ $variant == points || $variant == combined ]]; then
        sed -i 's/point_set.points\[0\]/point_set.points[i]/g' "$dir/pymunk/arbiter.py"
    fi
    if [[ $variant == veto || $variant == combined ]]; then
        sed -i '/^    _arb.state = d\["state"\]/a\    _arb.processCollision = d["admit"]
/^    d\["state"\] = _arbiter.state/a\    d["admit"] = _arbiter.processCollision' "$dir/pymunk/arbiter.py"
    fi
    run "$variant" env PYTHONPATH="$dir" "$py" "$d/decision.py"
    case $variant in
        orientation) sed '/ separate:/d' "$t/py";;
        points) sed '/two-point/d' "$t/py";;
        veto) sed '/active begin veto/d' "$t/py";;
        combined) sed '/^FAIL/d;s/exit=1/exit=0/' "$t/py";;
    esac | diff -u - "$t/$variant"
done
echo 'All single substitutions and combined strict outcomes matched.'
