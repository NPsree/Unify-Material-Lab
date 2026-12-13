#!/usr/bin/env bash
set -Eeuo pipefail

# Place this script in the Unify-Material-Lab repository root.
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"
[[ -f CMakeLists.txt && -d Shaders && -d Assets ]] || { echo 'Place unify-bench.sh in the Unify-Material-Lab root.' >&2; exit 1; }
command -v cmake >/dev/null || { echo 'cmake is required.' >&2; exit 1; }

choose_build() {
    local answer
    while true; do
        printf '\n1) build\n2) build-reference\n3) build-experiment\n' >&2
        read -rp 'Build directory: ' answer
        case "$answer" in
            1) BUILD=build; return;;
            2) BUILD=build-reference; return;;
            3) BUILD=build-experiment; return;;
        esac
    done
}
choose_gpu() {
    local answer
    while true; do
        printf '\n1) NVIDIA\n2) Intel\n3) Both\n'
        read -rp 'GPU: ' answer
        case "$answer" in
            1) GPUS=(nvidia); return;;
            2) GPUS=(intel); return;;
            3) GPUS=(nvidia intel); return;;
        esac
    done
}
choose_mode() {
    local answer
    while true; do
        printf '\n1) Throughput (no profiling)\n2) GPU stage profile\n3) Pipeline executable statistics\n'
        read -rp 'Mode [2]: ' answer
        case "${answer:-2}" in
            1) MODE=throughput; PROFILE=0; STATS=0; return;;
            2) MODE=profile; PROFILE=1; STATS=0; return;;
            3) MODE=stats; PROFILE=0; STATS=1; return;;
        esac
    done
}
choose_scene() {
    local answer
    while true; do
        printf '\n1) Static glass\n2) Glass + ripples\n3) MatMaps + ripples (stress)\n4) Static MatMaps\n'
        read -rp 'Scene [3]: ' answer
        case "${answer:-3}" in
            1) SCENE=static-glass; MATMAP=0; RIPPLE=0; return;;
            2) SCENE=glass-ripples; MATMAP=0; RIPPLE=1; return;;
            3) SCENE=matmap-ripples; MATMAP=1; RIPPLE=1; return;;
            4) SCENE=static-matmap; MATMAP=1; RIPPLE=0; return;;
        esac
    done
}
choose_repeats() {
    local answer
    if [[ "$MODE" == stats ]]; then REPEATS=1; return; fi
    while true; do
        read -rp 'Runs per GPU/build [3]: ' answer
        answer=${answer:-3}
        if [[ "$answer" =~ ^[1-9][0-9]?$ ]] && (( answer <= 20 )); then REPEATS=$answer; return; fi
    done
}
check_build() {
    local dir=$1
    [[ -x "$dir/unify-material-lab" && -f "$dir/Shaders/frag.spv" ]] || { echo "Missing binary or shader in $dir; build it first." >&2; return 1; }
}
build_selected() {
    choose_build
    printf '\nThis compiles the CURRENT working tree into %s.\n' "$BUILD"
    if [[ "$BUILD" != build && -e "$BUILD/unify-material-lab" ]]; then
        read -rp "Overwrite the existing $BUILD snapshot? [y/N]: " answer
        [[ "$answer" == y || "$answer" == Y ]] || return 0
    fi
    # Force regeneration of the fragment shader and its CMake dependency file.
    cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DUNIFY_SHADER_PROFILE=OFF -DUNIFY_PROFILE_NOISE=OFF -DUNIFY_NOISE_CACHE=OFF -DSHADER_OPTIMIZATION=-O -DSHADER_TARGET_ENV=vulkan1.0
    rm -f -- "$BUILD/Shaders/frag.spv" "$BUILD/Shaders/frag.spv.d"
    cmake --build "$BUILD" --parallel "$(nproc)"
    {
        date -Is
        git rev-parse HEAD 2>/dev/null || true
        git status --short 2>/dev/null || true
        printf '\nBuild settings:\n'
        grep -E '^(CMAKE_BUILD_TYPE|UNIFY_SHADER_PROFILE|UNIFY_PROFILE_NOISE|UNIFY_NOISE_CACHE|SHADER_OPTIMIZATION|SHADER_TARGET_ENV):' "$BUILD/CMakeCache.txt" || true
        printf '\nBinary and shader hashes:\n'
        sha256sum "$BUILD/unify-material-lab" "$BUILD"/Shaders/*.spv
    } > "$BUILD/benchmark-manifest.txt"
    echo "Built $BUILD. Other build directories were not rebuilt."
}
new_session() {
    mkdir -p benchmark-results
    SESSION=$(mktemp -d "$ROOT/benchmark-results/$(date +%Y%m%d-%H%M%S)-${MODE}-${SCENE}-XXXXXX")
    printf 'Mode=%s\nScene=%s\nRepeats=%s\n' "$MODE" "$SCENE" "$REPEATS" > "$SESSION/settings.txt"
    printf 'MatMaps=%s\nRipples=%s\nRippleInterval=0.1\nRippleLimit=10 (if supported)\n' "$MATMAP" "$RIPPLE" >> "$SESSION/settings.txt"
    printf 'Git HEAD at run time: ' >> "$SESSION/settings.txt"
    git rev-parse HEAD >> "$SESSION/settings.txt" 2>/dev/null || true
    echo "Logs: $SESSION"
}
run_one() {
    local gpu=$1 dir=$2 trial=$3 icd log
    icd="/usr/share/vulkan/icd.d/${gpu}_icd.json"
    [[ -r "$icd" ]] || { echo "Missing ICD: $icd" >&2; return 1; }
    check_build "$dir" || return 1
    log="$SESSION/${gpu}-${dir}-${trial}.txt"
    printf '\n========== %s | %s | run %s ==========%s\n' "$gpu" "$dir" "$trial" ""
    # No ambient feature masks or UBO limits. Preserve the old optimization
    # settings for older snapshots; newer builds hard-code many of them.
    if ! env -u VK_ICD_FILENAMES -u VK_ADD_DRIVER_FILES -u UNIFY_FEATURE_TEST -u UNIFY_SPECTRAL_SSBO \
        -u UNIFY_MATERIAL_UBO_LIMIT -u UNIFY_MATMAP_UBO_LIMIT -u UNIFY_ELEMENT_UBO_LIMIT -u UNIFY_RIPPLE_UBO_LIMIT \
        -u VK_LAYER_VALIDATE_SYNC -u VK_INSTANCE_LAYERS \
        VK_DRIVER_FILES="$icd" UNIFY_VALIDATION=0 UNIFY_HEADLESS=1 \
        UNIFY_PIPELINE_STATS="$STATS" UNIFY_PROFILE_GPU="$PROFILE" UNIFY_SPECTRAL_SPECIALIZE=0 \
        UNIFY_SEQUENTIAL=0 UNIFY_FILM_BENCHMARK=0 UNIFY_METAL_BENCHMARK=0 UNIFY_MATMAP_BENCHMARK="$MATMAP" \
        UNIFY_RIPPLE_BENCHMARK="$RIPPLE" UNIFY_RIPPLE_INTERVAL=0.1 UNIFY_RIPPLE_LIMIT=10 \
        UNIFY_INDEPENDENT_BACKDROPS=1 UNIFY_TEMPORAL_BACKDROP=1 UNIFY_TEMPORAL_REGIONS=1 \
        UNIFY_REUSE_BLUR=1 UNIFY_REUSE_BACKDROP=1 UNIFY_REGIONAL_CAPTURE=1 \
        UNIFY_BLUR_HALF_RES=1 UNIFY_BLUR_VARIABLE_RES=1 UNIFY_BLUR_COMPACT=1 \
        UNIFY_BLUR_FAST_DOWN=1 UNIFY_BLUR_FAST_UP=1 UNIFY_FULL_BLUR=0 UNIFY_FULL_BLUR_REGION=0 \
        "./$dir/unify-material-lab" 2>&1 | tee "$log"; then
        echo "Run failed; see $log" >&2; return 1
    fi
    if [[ "$gpu" == nvidia ]]; then grep -qi 'Selected GPU:.*NVIDIA' "$log" || { echo 'Unexpected GPU!' >&2; return 1; }
    else grep -qi 'Selected GPU:.*Intel' "$log" || { echo 'Unexpected GPU!' >&2; return 1; }; fi
    grep -q '^Average FPS:' "$log" || { echo 'Incomplete benchmark output.' >&2; return 1; }
    if [[ "$MODE" == stats ]]; then grep -q 'PIPELINE STATISTICS' "$log" || { echo 'Pipeline stats not captured; check the build.' >&2; return 1; }; fi
    if [[ "$MODE" == profile ]]; then grep -q '^Total GPU:' "$log" || { echo 'GPU profile not captured.' >&2; return 1; }; fi
}
record_build() {
    local dir=$1
    sha256sum "$dir/unify-material-lab" "$dir"/Shaders/*.spv > "$SESSION/${dir}-hashes.txt"
    if [[ -f "$dir/benchmark-manifest.txt" ]]; then cp "$dir/benchmark-manifest.txt" "$SESSION/${dir}-manifest.txt"; else echo "Warning: $dir has no build manifest (built outside this script)."; fi
}
compare() {
    command -v python3 >/dev/null || { echo 'python3 is required for comparisons.' >&2; return 1; }
    printf '\n1) build (existing baseline)\n2) build-reference (saved baseline)\n'
    read -rp 'Reference directory [2]: ' answer
    case "${answer:-2}" in 1) REF=build;; 2) REF=build-reference;; *) echo 'Invalid reference.'; return 1;; esac
    EXP=build-experiment
    check_build "$REF" || return 1
    check_build "$EXP" || return 1
    if cmp -s "$REF/Shaders/frag.spv" "$EXP/Shaders/frag.spv"; then
        echo 'WARNING: Fragment SPIR-V is identical in both builds. This may be intentional for a CPU-side experiment.'
    fi
    choose_gpu; choose_mode; choose_scene; choose_repeats; new_session
    record_build "$REF"; record_build "$EXP"
    for gpu in "${GPUS[@]}"; do
        for ((i=1; i<=REPEATS; i++)); do
            # Alternate order to reduce systematic clock/temperature bias.
            if (( i % 2 )); then run_one "$gpu" "$REF" "$i" || return 1; run_one "$gpu" "$EXP" "$i" || return 1
            else run_one "$gpu" "$EXP" "$i" || return 1; run_one "$gpu" "$REF" "$i" || return 1; fi
        done
    done
    python3 - "$SESSION" "$REF" "$EXP" "$MODE" "${GPUS[@]}" <<'PY' | tee "$SESSION/comparison.txt"
import re, sys, statistics as st
from pathlib import Path
root, ref, exp, mode, *gpus = sys.argv[1:]
root = Path(root)

def parse(p):
    s = p.read_text(errors='replace')
    out = {}
    def val(key):
        m = re.search(r'^' + re.escape(key) + r':\s*([0-9.eE+-]+)', s, re.M)
        return float(m[1]) if m else None
    out['Average FPS'] = val('Average FPS')
    gpu = [float(x) for x in re.findall(r'\| GPU:\s*([0-9.eE+-]+) ms', s)]
    if mode == 'profile':
        out['Total GPU (ms)'] = val('Total GPU')
        out['Blur (ms)'] = val('Total blur')
        for label in ['Backdrop capture','Background rendering','Presentation rendering']:
            out[label+' (ms)'] = val(label)
        layers = re.findall(r'^Layer (\d+) rendering:\s*([0-9.eE+-]+) ms',s,re.M)
        if layers: out['All layers (ms)'] = sum(float(x[1]) for x in layers)
        for idx,v in layers: out[f'Layer {idx} (ms)'] = float(v)
        for label in ['Actual captures/frame','Total dispatches/frame','Total blur pixels/frame']:
            out[label] = val(label)
    elif mode == 'throughput':
        out['Steady GPU (ms)'] = st.mean(gpu[1:]) if len(gpu)>1 else None
    else:
        # Only main scene fragment pipeline, never presentation.
        m = re.search(r'^Shader: .*[/\\]frag\.spv\s*\n(.*?)(?=^=+\s*$|\Z)', s, re.M|re.S)
        if m:
            for block in re.split(r'^Executable: ',m[1],flags=re.M)[1:]:
                name = block.splitlines()[0].strip()
                for label, number in re.findall(r'^([^:\n]+):\s*(-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)\s*$',block,re.M):
                    if label != 'Source hash': out[f'{name} / {label}'] = float(number)
        out.pop('Average FPS',None)
    return {k:v for k,v in out.items() if v is not None}

for gpu in gpus:
    print(f'\n=== {gpu.upper()} | {ref} vs {exp} | {mode} ===')
    groups = [[parse(p) for p in sorted(root.glob(f'{gpu}-{d}-[0-9]*.txt'))] for d in (ref,exp)]
    print(f'Runs: {len(groups[0])} / {len(groups[1])}')
    if not all(groups): continue
    keys = list(dict.fromkeys(k for group in groups for run in group for k in run))
    print(f'{"Metric":40} {"Reference":>14} {"Experiment":>14} {"Change":>12}')
    for k in keys:
        vals = [[r[k] for r in group if k in r] for group in groups]
        if not all(vals):
            print(f'{k:40} '+ ' | '.join(f'{st.median(v):.6g}' if v else 'not exposed' for v in vals)); continue
        a,b = map(st.median,vals)
        delta=f'{(b/a-1)*100:+.2f}%' if a else ('unchanged' if b==0 else 'n/a')
        print(f'{k:40} {a:14.6g} {b:14.6g} {delta:>12}')
    if mode != 'stats': print('Medians of per-run metrics; negative time change is better, positive FPS change is better.')
    else: print('Compiler statistics only; do not interpret capture-enabled FPS as production performance.')
PY
    echo "Comparison saved to $SESSION/comparison.txt"
}
run_selected() {
    choose_build; check_build "$BUILD" || return 1
    choose_gpu; choose_mode; choose_scene; choose_repeats; new_session
    record_build "$BUILD"
    for gpu in "${GPUS[@]}"; do for ((i=1;i<=REPEATS;i++)); do run_one "$gpu" "$BUILD" "$i" || return 1; done; done
}
while true; do
    printf '\n======== UNIFY BENCH ========\n1) Build\n2) Run\n3) Compare reference vs experiment\n4) Exit\n'
    read -rp 'Action: ' action || exit 0
    case "$action" in
        1) build_selected;;
        2) run_selected || echo 'Run aborted.' >&2;;
        3) compare || echo 'Comparison aborted.' >&2;;
        4) exit 0;;
        *) echo 'Invalid option.';;
    esac
done
