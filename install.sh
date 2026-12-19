#!/bin/sh
# Novus installer (novusc + novus-lsp) for Linux and macOS.
#
# Quick install:
#   curl -fsSL https://raw.githubusercontent.com/ezTxmMC/novus/master/install.sh | sh
#
# Options (CLI flags or environment variables):
#   --version <tag>   / NOVUS_VERSION=<tag>     install a specific release tag
#   --dir <path>      / NOVUS_INSTALL_DIR=<dir> target bin directory (default: ~/.local/bin, or /usr/local/bin as root)
#   --from-source     / NOVUS_FROM_SOURCE=1     build novusc + novus-lsp from git source instead of downloading binaries
#   --no-lsp            / NOVUS_NO_LSP=1            install only novusc, skip novus-lsp
#   --require-checksum  / NOVUS_REQUIRE_CHECKSUM=1  fail if release has no SHA256SUMS
#   --repo <o/r>        / NOVUS_REPO=<owner/repo>   GitHub repository (default: ezTxmMC/novus)
#   --help, -h                                      show this help
set -eu

REPO="${NOVUS_REPO:-ezTxmMC/novus}"
VERSION="${NOVUS_VERSION:-}"
INSTALL_DIR="${NOVUS_INSTALL_DIR:-}"
FROM_SOURCE="${NOVUS_FROM_SOURCE:-0}"
NO_LSP="${NOVUS_NO_LSP:-0}"
REQUIRE_CHECKSUM="${NOVUS_REQUIRE_CHECKSUM:-0}"
TMP_DIR=""

say() {
    printf '%s\n' "$*"
}

warn() {
    printf 'warning: %s\n' "$*" >&2
}

die() {
    printf 'error: %s\n' "$*" >&2
    exit 1
}

cleanup() {
    if [ -n "$TMP_DIR" ] && [ -d "$TMP_DIR" ]; then
        rm -rf "$TMP_DIR"
    fi
}
trap cleanup EXIT INT TERM

print_help() {
    cat << 'EOF'
Novus installer (novusc + novus-lsp)

Usage:
  curl -fsSL https://raw.githubusercontent.com/ezTxmMC/novus/master/install.sh | sh
  sh install.sh [options]

Options:
  --version <tag>   Install a specific release tag (e.g. v0.1.0-pre.alpha.12)
  --dir <path>      Install directory (default: ~/.local/bin, or /usr/local/bin as root)
  --from-source       Clone and bootstrap novusc + novus-lsp from source
  --no-lsp            Skip installing novus-lsp
  --require-checksum  Fail if SHA256SUMS is missing from the release
  --repo <o/r>        GitHub repo (default: ezTxmMC/novus)
  -h, --help          Show this help

Environment variables:
  NOVUS_VERSION, NOVUS_INSTALL_DIR, NOVUS_FROM_SOURCE, NOVUS_NO_LSP, NOVUS_REQUIRE_CHECKSUM, NOVUS_REPO
EOF
}

parse_args() {
    while [ "$#" -gt 0 ]; do
        case "$1" in
            --version)
                [ "$#" -ge 2 ] || die "--version requires a value"
                VERSION="$2"
                shift 2
                ;;
            --dir)
                [ "$#" -ge 2 ] || die "--dir requires a value"
                INSTALL_DIR="$2"
                shift 2
                ;;
            --repo)
                [ "$#" -ge 2 ] || die "--repo requires a value"
                REPO="$2"
                shift 2
                ;;
            --from-source)
                FROM_SOURCE=1
                shift
                ;;
            --no-lsp)
                NO_LSP=1
                shift
                ;;
            --require-checksum)
                REQUIRE_CHECKSUM=1
                shift
                ;;
            -h|--help)
                print_help
                exit 0
                ;;
            *)
                die "unknown option: $1 (try --help)"
                ;;
        esac
    done
}

default_install_dir() {
    if [ -n "$INSTALL_DIR" ]; then
        return
    fi
    if [ "$(id -u)" -eq 0 ]; then
        INSTALL_DIR="/usr/local/bin"
        return
    fi
    INSTALL_DIR="$HOME/.local/bin"
}

detect_http_tool() {
    if command -v curl >/dev/null 2>&1; then
        printf 'curl'
        return
    fi
    if command -v wget >/dev/null 2>&1; then
        printf 'wget'
        return
    fi
    die "curl or wget is required to download Novus"
}

http_get() {
    url="$1"
    tool="$(detect_http_tool)"
    if [ "$tool" = "curl" ]; then
        curl -fsSL -H "Accept: application/vnd.github+json" -H "User-Agent: novus-installer" "$url"
        return
    fi
    wget -qO- --header="Accept: application/vnd.github+json" --header="User-Agent: novus-installer" "$url"
}

http_download() {
    url="$1"
    dest="$2"
    tool="$(detect_http_tool)"
    if [ "$tool" = "curl" ]; then
        curl -fsSL -o "$dest" "$url"
        return
    fi
    wget -qO "$dest" "$url"
}

detect_target() {
    os="$(uname -s)"
    arch="$(uname -m)"

    case "$arch" in
        x86_64|amd64) arch="x86_64" ;;
        aarch64|arm64) arch="aarch64" ;;
        *)
            printf ''
            return
            ;;
    esac

    case "$os" in
        Linux)
            libc="gnu"
            if [ "$arch" = "x86_64" ]; then
                if command -v ldd >/dev/null 2>&1 && ldd --version 2>&1 | grep -qi musl; then
                    libc="musl"
                elif [ ! -e /lib/x86_64-linux-gnu/libc.so.6 ] && [ ! -e /lib64/ld-linux-x86-64.so.2 ] && [ -e /lib/ld-musl-x86_64.so.1 ]; then
                    libc="musl"
                fi
            fi
            printf '%s-linux-%s' "$arch" "$libc"
            ;;
        Darwin)
            printf '%s-macos' "$arch"
            ;;
        MINGW*|MSYS*|CYGWIN*)
            printf '%s-windows-gnu.exe' "$arch"
            ;;
        *)
            printf ''
            ;;
    esac
}

resolve_latest_tag_with_prefix() {
    prefix="$1"
    # Releases API returns newest releases including pre-releases; split fields so sed matches the first entry.
    body="$(http_get "https://api.github.com/repos/$REPO/releases?per_page=30" 2>/dev/null || true)"
    tag="$(printf '%s' "$body" | tr ',' '\n' | sed -n "s/.*\"tag_name\"[[:space:]]*:[[:space:]]*\"\(${prefix}[^\"]*\)\".*/\1/p" | head -n 1)"
    if [ -n "$tag" ]; then
        printf '%s' "$tag"
        return
    fi
    # Fallback: parse tags API if releases API returned nothing.
    body="$(http_get "https://api.github.com/repos/$REPO/tags?per_page=30" 2>/dev/null || true)"
    tag="$(printf '%s' "$body" | tr ',' '\n' | sed -n "s/.*\"name\"[[:space:]]*:[[:space:]]*\"\(${prefix}[^\"]*\)\".*/\1/p" | head -n 1)"
    printf '%s' "$tag"
}

resolve_latest_tag() {
    if [ -n "$VERSION" ]; then
        printf '%s' "$VERSION"
        return
    fi
    resolve_latest_tag_with_prefix "v"
}

resolve_latest_lsp_tag() {
    resolve_latest_tag_with_prefix "lsp-v"
}

compute_sha256() {
    file="$1"
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$file" | awk '{print tolower($1)}'
        return
    fi
    if command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$file" | awk '{print tolower($1)}'
        return
    fi
    printf ''
}

verify_release_checksum() {
    base_url="$1"
    asset_name="$2"
    staged_file="$3"
    sums_file="$TMP_DIR/SHA256SUMS.$(printf '%s' "$asset_name" | tr '/' '_')"
    if ! http_download "$base_url/SHA256SUMS" "$sums_file" 2>/dev/null; then
        if [ "$REQUIRE_CHECKSUM" = "1" ]; then
            die "SHA256SUMS missing from release at $base_url (--require-checksum set)"
        fi
        warn "SHA256SUMS not found in release (skipping checksum verification)"
        return 0
    fi
    expected="$(awk -v name="$asset_name" '{
        f = $2
        sub(/^\*/, "", f)
        sub(/^\.\//, "", f)
        if (f == name) { print tolower($1); exit }
    }' "$sums_file")"
    if [ -z "$expected" ]; then
        if [ "$REQUIRE_CHECKSUM" = "1" ]; then
            die "no SHA256SUMS entry for $asset_name (--require-checksum set)"
        fi
        warn "no SHA256SUMS entry for $asset_name (skipping checksum verification)"
        return 0
    fi
    actual="$(compute_sha256 "$staged_file")"
    if [ -z "$actual" ]; then
        if [ "$REQUIRE_CHECKSUM" = "1" ]; then
            die "sha256sum/shasum not installed (--require-checksum set)"
        fi
        warn "sha256sum/shasum not found (skipping checksum verification)"
        return 0
    fi
    if [ "$actual" != "$expected" ]; then
        rm -f "$staged_file"
        die "SHA-256 mismatch for $asset_name! expected=$expected actual=$actual"
    fi
    say "Verified SHA-256 ($asset_name): $(printf '%s' "$actual" | cut -c1-12)..."
}

install_binary() {
    src="$1"
    name="$2"
    dest="$INSTALL_DIR/$name"
    stage="$INSTALL_DIR/.$name.tmp.$$"

    chmod 755 "$src"
    cp "$src" "$stage"
    chmod 755 "$stage"
    mv -f "$stage" "$dest"

    if [ "$(uname -s)" = "Darwin" ] && command -v xattr >/dev/null 2>&1; then
        xattr -d com.apple.quarantine "$dest" >/dev/null 2>&1 || true
    fi
}

install_from_source() {
    command -v git >/dev/null 2>&1 || die "git is required for --from-source"
    check_c_compiler_required
    src_dir="$TMP_DIR/novus"
    say "Cloning https://github.com/$REPO ..."
    if [ -n "$VERSION" ]; then
        git clone --quiet --depth 1 --branch "$VERSION" "https://github.com/$REPO.git" "$src_dir"
    else
        git clone --quiet --depth 1 "https://github.com/$REPO.git" "$src_dir"
    fi
    say "Bootstrapping novusc from source ..."
    (cd "$src_dir" && sh scripts/bootstrap.sh)
    src_ext=""
    case "$(uname -s 2>/dev/null || echo unknown)" in
        MINGW*|MSYS*|CYGWIN*) src_ext=".exe" ;;
    esac
    install_binary "$src_dir/build/novusc$src_ext" "novusc$src_ext"
    if [ "$NO_LSP" != "1" ]; then
        say "Building novus-lsp from source ..."
        (cd "$src_dir" && "./build/novusc$src_ext" build lsp/main.nv -o "build/novus-lsp$src_ext")
        install_binary "$src_dir/build/novus-lsp$src_ext" "novus-lsp$src_ext"
    fi
}

install_from_release() {
    target="$1"
    tag="$(resolve_latest_tag)"
    if [ -z "$tag" ]; then
        warn "could not determine latest release tag from GitHub; falling back to source build"
        install_from_source
        return
    fi

    ext=""
    case "$target" in
        *.exe) ext=".exe" ;;
    esac
    base_url="https://github.com/$REPO/releases/download/$tag"
    novusc_url="$base_url/novusc-$target"

    say "Downloading novusc ($tag, $target) ..."
    if ! http_download "$novusc_url" "$TMP_DIR/novusc$ext" 2>/dev/null; then
        warn "no prebuilt binary at $novusc_url; falling back to source build"
        install_from_source
        return
    fi
    verify_release_checksum "$base_url" "novusc-$target" "$TMP_DIR/novusc$ext"

    chmod 755 "$TMP_DIR/novusc$ext"
    if ! "$TMP_DIR/novusc$ext" version >/dev/null 2>&1; then
        warn "downloaded binary failed self-check; falling back to source build"
        install_from_source
        return
    fi

    install_binary "$TMP_DIR/novusc$ext" "novusc$ext"

    if [ "$NO_LSP" != "1" ]; then
        lsp_tag="$(resolve_latest_lsp_tag)"
        if [ -z "$lsp_tag" ]; then
            lsp_tag="$tag"
        fi
        lsp_base="https://github.com/$REPO/releases/download/$lsp_tag"
        lsp_url="$lsp_base/novus-lsp-$target"
        say "Downloading novus-lsp ($lsp_tag, $target) ..."
        if http_download "$lsp_url" "$TMP_DIR/novus-lsp$ext" 2>/dev/null; then
            verify_release_checksum "$lsp_base" "novus-lsp-$target" "$TMP_DIR/novus-lsp$ext"
            install_binary "$TMP_DIR/novus-lsp$ext" "novus-lsp$ext"
        elif [ "$lsp_tag" != "$tag" ] && http_download "$base_url/novus-lsp-$target" "$TMP_DIR/novus-lsp$ext" 2>/dev/null; then
            verify_release_checksum "$base_url" "novus-lsp-$target" "$TMP_DIR/novus-lsp$ext"
            install_binary "$TMP_DIR/novus-lsp$ext" "novus-lsp$ext"
        else
            warn "novus-lsp-$target was not attached to release $lsp_tag (skipped)"
        fi
    fi
}

check_c_compiler_required() {
    if command -v gcc >/dev/null 2>&1 || command -v clang >/dev/null 2>&1 || command -v cc >/dev/null 2>&1; then
        return
    fi
    die "a C compiler (gcc, clang or cc) is required to build Novus"
}

check_c_compiler_advisory() {
    if command -v gcc >/dev/null 2>&1 || command -v clang >/dev/null 2>&1 || command -v cc >/dev/null 2>&1 || command -v zig >/dev/null 2>&1; then
        return
    fi
    warn "no C compiler (gcc, clang, cc, or zig) found on PATH — novusc needs one to compile Novus programs"
}

print_path_hint() {
    case ":${PATH:-}:" in
        *":$INSTALL_DIR:"*) return ;;
    esac
    say ""
    say "Add Novus to your PATH:"
    say "  export PATH=\"$INSTALL_DIR:\$PATH\""
    say ""
    say "To make it permanent, add that line to ~/.bashrc, ~/.zshrc, or ~/.profile."
}

main() {
    parse_args "$@"
    default_install_dir

    mkdir -p "$INSTALL_DIR" 2>/dev/null || die "cannot create $INSTALL_DIR (try --dir ~/.local/bin or run with sudo)"
    [ -w "$INSTALL_DIR" ] || die "$INSTALL_DIR is not writable (try --dir ~/.local/bin or run with sudo)"

    TMP_DIR="$(mktemp -d)"

    if [ "$FROM_SOURCE" = "1" ]; then
        install_from_source
    else
        target="$(detect_target)"
        if [ -z "$target" ]; then
            warn "no prebuilt target for $(uname -s)/$(uname -m); building from source"
            install_from_source
        else
            install_from_release "$target"
        fi
    fi

    ext=""
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*) ext=".exe" ;;
    esac

    installed="$("$INSTALL_DIR/novusc$ext" version 2>/dev/null || printf 'novusc')"
    say ""
    say "Installed $installed -> $INSTALL_DIR/novusc$ext"
    if [ -x "$INSTALL_DIR/novus-lsp$ext" ]; then
        say "Installed novus-lsp -> $INSTALL_DIR/novus-lsp$ext"
    fi
    check_c_compiler_advisory
    print_path_hint
    say ""
    say "Run 'novusc help' to get started, or 'novusc upgrade' later to update."
}

main "$@"
