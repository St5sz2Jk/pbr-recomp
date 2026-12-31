#!/bin/bash
# setup.sh: gets the pinned decomp and Aurora and applies our patches. Needs network only for this step.
set -e; . "$(dirname "$0")/env.sh"
if [ ! -d work/decomp ]; then
    git clone -q -c core.autocrlf=false "$DECOMP_REPO" work/decomp
    git -C work/decomp checkout -q -b pc "$DECOMP_COMMIT"
    git -C work/decomp -c user.name="${GIT_COMMITTER_NAME:-pbr-recomp}" -c user.email="${GIT_COMMITTER_EMAIL:-pbr-recomp@localhost}" am -q "$R"/patches/decomp/*.patch
fi
echo "decomp: $(git -C work/decomp rev-list --count "$DECOMP_COMMIT"..pc) patches on ${DECOMP_COMMIT:0:8}"
[ "$OS" != Windows_NT ] || exec bash tools/setup-windows.sh
if [ ! -d "$AURORA_DIR" ]; then
    git clone -q "$AURORA_REPO" "$AURORA_DIR"; git -C "$AURORA_DIR" checkout -q "$AURORA_COMMIT"
    git -C "$AURORA_DIR" apply "$R"/patches/aurora/*.patch
fi
if [ ! -d "$AURORA_BUILD" ]; then
    mkdir -p "$AURORA_BUILD"
    box --share-net --ro-bind-try /run/systemd/resolve /run/systemd/resolve -- \
        cmake -S "$AURORA_DIR" -B "$AURORA_BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DAURORA_RVL=ON \
        -DAURORA_ENABLE_DVD=OFF -DAURORA_ENABLE_TESTS=OFF -DAURORA_ENABLE_THP=OFF -DAURORA_DAWN_PROVIDER=vendor -DAURORA_SDL3_PROVIDER=vendor \
        -DDAWN_ENABLE_DESKTOP_GL=OFF -DDAWN_ENABLE_OPENGLES=OFF -DCMAKE_DISABLE_FIND_PACKAGE_absl=ON
    box -- ninja -C "$AURORA_BUILD"
fi
echo "Aurora: $AURORA_BUILD"
