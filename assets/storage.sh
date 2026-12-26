# SPDX-FileCopyrightText: 2026 minelogy-dev
# SPDX-License-Identifier: MIT

# Run by /bin/sh -c. All variable inputs arrive on stdin, never as shell code.
set -eu
umask 077
export LC_ALL=C
die() { printf '%s\n' "$1" >&2; exit 1; }
readline() { IFS= read -r "$1" || die 'Incomplete request'; }
hash() {
    if command -v sha256sum >/dev/null 2>&1; then
        result=$(sha256sum < "$1") || exit 1
    else
        result=$(shasum -a 256 < "$1") || exit 1
    fi
    printf '%s' "${result%% *}"
}
readline op
readline dir
readline name
readline expected
readline updated
case "$dir" in
    '~') dir=$HOME ;;
    '~/'*) dir=$HOME/${dir#??} ;;
    /*) ;;
    *) die 'Invalid path' ;;
esac
case "$name" in
    */*|.*) die 'Invalid file name' ;;
    config|*.conf|'') ;;
    *) die 'Invalid file name' ;;
esac
[ ! -L "$dir" ] || die 'SYMLINK'
if [ "$dir" = "$HOME/.ssh" ] && [ ! -e "$dir" ]; then
    if [ "$op" = write ]; then
        mkdir -m 700 "$dir" || die 'Cannot create ~/.ssh'
    else
        printf 'DESK1\nmissing\n'
        exit 0
    fi
fi
cd -P "$dir" || die 'NO_DIRECTORY'
case "$(pwd -P)" in /|/etc|/etc/*|/private/etc|/private/etc/*|/usr|/usr/*) die 'SYSTEM_PATH' ;; esac
[ -O . ] || die 'OWNER'
[ -r . ] && [ -x . ] || die 'NO_DIRECTORY'
if [ "$op" = list ]; then
    printf 'DESK1\nlist\n'
    for candidate in config *.conf; do
        [ ! -L "$candidate" ] && [ -f "$candidate" ] && [ -O "$candidate" ] || continue
        printf '%s\000' "$candidate"
    done
    # Only names, never bytes. Pair arbitrary key names with their .pub files.
    for key in id_* *.pem *.key *.[pP][uU][bB]; do
        [ ! -L "$key" ] && [ -f "$key" ] && [ -O "$key" ] || continue
        case "$key" in
            *-cert.[pP][uU][bB]) continue ;;
            *.[pP][uU][bB])
                stem=${key%.*}
                if [ ! -L "$stem" ] && [ -f "$stem" ] && [ -O "$stem" ]; then
                    printf 'K/%s\000' "$stem"
                fi
                continue ;;
        esac
        printf 'K/%s\000' "$key"
    done
    exit 0
fi
target=./$name
check_target() {
    [ ! -L "$target" ] || die 'SYMLINK'
    if [ -e "$target" ]; then
        [ -f "$target" ] && [ -O "$target" ] || die 'OWNER'
        [ -r "$target" ] || die 'Not readable'
        [ "$(wc -c < "$target")" -le 1048576 ] || die 'SIZE'
    fi
}
check_target
if [ "$op" = read ]; then
    if [ -e "$target" ]; then
        printf 'DESK1\nfile\n'
        head -c 1048577 "$target"
    else
        printf 'DESK1\nmissing\n'
    fi
    exit 0
fi
[ "$op" = write ] || die 'Invalid operation'
tmp=$(mktemp ./.sshdesk.XXXXXXXX) || die 'Cannot create temporary file'
trap 'rm -f "$tmp"' EXIT
trap 'exit 1' HUP INT TERM
cat > "$tmp"
[ "$(hash "$tmp")" = "$updated" ] || die 'INCOMPLETE'
chmod 600 "$tmp"
check_target
if [ "$expected" = new ]; then
    [ ! -e "$target" ] || die 'CONFLICT'
    ln "$tmp" "$target" || die 'CONFLICT'
else
    [ -f "$target" ] && [ "$(hash "$target")" = "$expected" ] || die 'CONFLICT'
    [ -w "$target" ] || die 'Not writable'
    mv -f "$tmp" "$target"
fi
printf 'DESK1\nsaved\n'
