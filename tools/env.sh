# Sourced by the other tools: sets the paths and the sandbox
R=$(readlink -f "$(dirname "${BASH_SOURCE[0]}")/.."); cd "$R"
. ./pins.env; [ -f "${LOCAL_ENV:-local.env}" ] && . "./${LOCAL_ENV:-local.env}"
abs() { readlink -m "$1"; }
DECOMP=$R/work/decomp
DISC=$(abs "${DISC:-disc}")
AURORA_DIR=$(abs "${AURORA_DIR:-work/aurora}"); AURORA_BUILD=$(abs "${AURORA_BUILD:-work/aurora-build}")
mkdir -p work/obj work/out work/run "$DISC"
# box [bwrap options...] -- command...: no network, home hidden, only work/ and the Aurora build writable
box() {
    local o=(); while [ "$1" != -- ]; do o+=("$1"); shift; done; shift
    local b=(); for d in "$AURORA_DIR" "$DISC"; do [ -d "$d" ] && b+=(--ro-bind "$d" "$d"); done
    [ -d "$AURORA_BUILD" ] && b+=(--bind "$AURORA_BUILD" "$AURORA_BUILD")
    bwrap --unshare-all --die-with-parent --clearenv --ro-bind /usr /usr --ro-bind /etc /etc --symlink usr/bin /bin --symlink usr/bin /sbin --symlink usr/lib /lib --symlink usr/lib /lib64 \
        --proc /proc --dev /dev --tmpfs /tmp --tmpfs "$HOME" --ro-bind "$R" "$R" --bind "$R/work" "$R/work" "${b[@]}" \
        --setenv HOME "$HOME" --setenv PATH /usr/bin --setenv TERM dumb --setenv AURORA_DIR "$AURORA_DIR" --setenv AURORA_BUILD "$AURORA_BUILD" $( [[ " ${o[*]} " == *" --chdir "* ]] || echo "--chdir $R") "${o[@]}" "$@"
}
