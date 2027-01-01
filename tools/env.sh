# Sourced by the other tools: sets the paths and the sandbox
R=$(readlink -f "$(dirname "${BASH_SOURCE[0]}")/..")
# Windows itself, with MSYS2: paths that every program there understands, and UTF-8 in Python
if [ "$OS" = Windows_NT ]; then
    [ "$MSYSTEM" = UCRT64 ] || { echo 'please use the "MSYS2 UCRT64" window'; exit 1; }
    R=$(cygpath -m "$R"); export PYTHONUTF8=1
fi
cd "$R"
. ./pins.env; [ -f "${LOCAL_ENV:-local.env}" ] && . "./${LOCAL_ENV:-local.env}"
abs() { if [ "$OS" = Windows_NT ]; then cygpath -am "$1"; else readlink -m "$1"; fi; }
DECOMP=$R/work/decomp
DISC=$(abs "${DISC:-disc}")
AURORA_DIR=$(abs "${AURORA_DIR:-work/aurora}"); AURORA_BUILD=$(abs "${AURORA_BUILD:-work/aurora-build}")
mkdir -p work/obj work/out work/run "$DISC"
# The Japanese disc lacks some archives that the code looks for: they are made out of its own files, beside them
japanese_files() {
    [ -f "$DISC/files/common.fsys" ] && [ ! -f "$DISC/files/mes_name_f.fsys" ] || { rm -rf "$DISC/japanese"; return 0; }
    rm -rf "$DISC/japanese"; python3 tools/japanese.py "$DISC/files" "$DISC/japanese"
}
# There is no such sandbox on Windows: only the variables and the folder of box's options count
no_box() (
    export AURORA_DIR AURORA_BUILD
    while [ "$1" != -- ]; do
        case $1 in --setenv) export "$2=$3"; shift 3;; --chdir) cd "$2"; shift 2;; --*bind*) shift 3;; *) shift;; esac
    done; shift; "$@"
)
# box [bwrap options...] -- command...: no network, home hidden, only work/ and the Aurora build writable
box() {
    if [ "$OS" = Windows_NT ]; then no_box "$@"; return; fi
    local o=(); while [ "$1" != -- ]; do o+=("$1"); shift; done; shift
    local b=(); for d in "$AURORA_DIR" "$DISC"; do [ -d "$d" ] && b+=(--ro-bind "$d" "$d"); done
    [ -d "$AURORA_BUILD" ] && b+=(--bind "$AURORA_BUILD" "$AURORA_BUILD")
    bwrap --unshare-all --die-with-parent --clearenv --ro-bind /usr /usr --ro-bind /etc /etc --symlink usr/bin /bin --symlink usr/bin /sbin --symlink usr/lib /lib --symlink usr/lib /lib64 \
        --proc /proc --dev /dev --tmpfs /tmp --tmpfs "$HOME" --ro-bind "$R" "$R" --bind "$R/work" "$R/work" "${b[@]}" \
        --setenv HOME "$HOME" --setenv PATH /usr/bin --setenv TERM dumb --setenv AURORA_DIR "$AURORA_DIR" --setenv AURORA_BUILD "$AURORA_BUILD" $( [[ " ${o[*]} " == *" --chdir "* ]] || echo "--chdir $R") "${o[@]}" "$@"
}
