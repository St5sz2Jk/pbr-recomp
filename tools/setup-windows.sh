#!/bin/bash
# setup-windows.sh: gets what a Windows build needs, into work/win. On Linux run setup.sh first; on Windows setup.sh calls this.
# Dawn and SDL are the official ready-made ones. Needs clang, lld and the MinGW-w64 libraries.
set -e; . "$(dirname "$0")/env.sh"
W=$R/work/win; mkdir -p "$W/dl"
get() { # file, address, checksum, folder
    [ -d "$W/dl/$4" ] && return
    [ -f "$W/dl/$1" ] || curl -fsSL -o "$W/dl/$1" "$2/$1"
    echo "$3  $W/dl/$1" | sha256sum -c --quiet; mkdir -p "$W/dl/$4"; tar xzf - -C "$W/dl/$4" < "$W/dl/$1"
}
get dawn-windows-amd64.tar.gz https://github.com/encounter/dawn/releases/download/v20260807.225922 42a7a295c87b2e8a36312e2f84a5823aac63325e8e1d271bc7ced6f83bfb075f dawn
get SDL3-devel-3.4.20-mingw.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-3.4.20 d2d3bf3fb97a90b22e908a306d7362631ef1bab229d988fe6669595dc29cd9ed sdl
if [ ! -d "$W/aurora" ]; then
    git clone -q -c core.autocrlf=false "$AURORA_REPO" "$W/aurora"; git -C "$W/aurora" checkout -q "$AURORA_COMMIT"
    git -C "$W/aurora" apply "$R"/patches/aurora/*.patch
fi
if [ ! -f "$W/aurora-build/build.ninja" ]; then
    box --share-net --ro-bind-try /run/systemd/resolve /run/systemd/resolve -- \
        cmake -S "$W/aurora" -B "$W/aurora-build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$R/tools/mingw.cmake" -DAURORA_RVL=ON \
        -DAURORA_ENABLE_DVD=OFF -DAURORA_ENABLE_TESTS=OFF -DAURORA_ENABLE_THP=OFF -DBUILD_SHARED_LIBS=OFF -DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON \
        -DAURORA_DAWN_PROVIDER=package -DFETCHCONTENT_SOURCE_DIR_DAWN_PREBUILT="$W/dl/dawn" \
        -DAURORA_SDL3_PROVIDER=system -DSDL3_DIR="$W/dl/sdl/SDL3-3.4.20/x86_64-w64-mingw32/lib/cmake/SDL3"
fi
box -- ninja -k 0 -C "$W/aurora-build"
echo "Aurora for Windows: $W/aurora-build"
