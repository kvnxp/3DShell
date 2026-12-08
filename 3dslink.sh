#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
BINARY="$ROOT/3DShell.3dsx"
HOST_TOOL=""
ADDRESS=""
RETRIES=""
SERVER=0
BUILD=0
CUSTOM_BINARY=""
EXTRA_ARGS=()

print_usage() {
    cat <<'EOF'
Usage: ./3dslink.sh [options] [-- extra 3dslink args]

Options:
  -b, --binary PATH    Use the specified .3dsx file instead of dist/boot.3dsx
  -a, --address ADDR   Hostname or IPv4 address of the 3DS
  -r, --retries N      Number of times to ping before giving up
  -s, --server         Start the 3dslink server after upload
  --build              Build the project before uploading
  -h, --help           Show this help

If no binary path is provided, this script uploads dist/boot.3dsx.
EOF
}

detect_3dslink() {
    if [[ -n "${DEVKITPRO:-}" && -x "${DEVKITPRO}/tools/bin/3dslink" ]]; then
        HOST_TOOL="${DEVKITPRO}/tools/bin/3dslink"
    elif command -v 3dslink >/dev/null 2>&1; then
        HOST_TOOL="$(command -v 3dslink)"
    elif [[ -x "/opt/devkitpro/tools/bin/3dslink" ]]; then
        HOST_TOOL="/opt/devkitpro/tools/bin/3dslink"
    else
        echo "Error: 3dslink binary not found. Set DEVKITPRO or install devkitPro tools."
        exit 1
    fi
}

ensure_build() {
    if [[ ! -f "$BINARY" ]]; then
        echo "Build output not found at $BINARY"
        echo "Run ./build.sh or use --build to build before uploading."
        exit 1
    fi
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        -h|--help)
            print_usage
            exit 0
            ;;
        --build)
            BUILD=1
            shift
            ;;
        -b|--binary)
            if [[ -z "${2:-}" ]]; then
                echo "Error: missing argument for $1"
                exit 1
            fi
            CUSTOM_BINARY="$2"
            shift 2
            ;;
        --binary=*)
            CUSTOM_BINARY="${1#*=}"
            shift
            ;;
        -a|--address)
            if [[ -z "${2:-}" ]]; then
                echo "Error: missing argument for $1"
                exit 1
            fi
            ADDRESS="$2"
            shift 2
            ;;
        --address=*)
            ADDRESS="${1#*=}"
            shift
            ;;
        -r|--retries)
            if [[ -z "${2:-}" ]]; then
                echo "Error: missing argument for $1"
                exit 1
            fi
            RETRIES="$2"
            shift 2
            ;;
        --retries=*)
            RETRIES="${1#*=}"
            shift
            ;;
        -s|--server)
            SERVER=1
            shift
            ;;
        --)
            shift
            EXTRA_ARGS+=("$@")
            break
            ;;
        *)
            EXTRA_ARGS+=("$1")
            shift
            ;;
    esac
done

if [[ -n "$CUSTOM_BINARY" ]]; then
    BINARY="$CUSTOM_BINARY"
fi

if [[ $BUILD -eq 1 ]]; then
    echo "Building project before uploading..."
    sh "$ROOT/build.sh"
fi

if [[ ! -f "$BINARY" ]]; then
    ensure_build
fi

detect_3dslink

CMD=("$HOST_TOOL")
if [[ -n "$ADDRESS" ]]; then
    CMD+=("--address" "$ADDRESS")
fi
if [[ -n "$RETRIES" ]]; then
    CMD+=("--retries" "$RETRIES")
fi
if [[ $SERVER -eq 1 ]]; then
    CMD+=("--server")
fi
CMD+=("$BINARY")
if [[ ${#EXTRA_ARGS[@]} -gt 0 ]]; then
    CMD+=("${EXTRA_ARGS[@]}")
fi

echo "Running: ${CMD[*]}"
exec "${CMD[@]}"
