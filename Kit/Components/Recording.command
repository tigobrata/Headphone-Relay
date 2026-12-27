#!/bin/zsh -f
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
cd "${0:A:h}"
[[ $EUID != 0 && $# == 1 && ( $1 == restore || $1 == recover ) ]] || exit 2
lock=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)hr-universal-lifecycle.lock
zmodload zsh/system
if [[ -e "$lock" || -L "$lock" ]]; then
    [[ -O "$lock" && -f "$lock" && ! -L "$lock" && "$(/usr/bin/stat -f %l "$lock")" == 1 ]] || exit 2
else
    (set -C; : >"$lock")
fi
zsystem flock -t 1 "$lock" || { print 'Another change is in progress.'; exit 2; }
[[ ! -L ./SingleOutput && -x ./SingleOutput ]] || exit 2
print -r -- '@OUTPUT@  SingleOutput' | /usr/bin/shasum -a 256 -c - >/dev/null
/usr/bin/codesign --verify --strict --all-architectures ./SingleOutput
./SingleOutput "--$1"
