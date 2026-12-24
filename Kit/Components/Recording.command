#!/bin/zsh -f
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
cd "${0:A:h}"
[[ $EUID != 0 && $# == 1 && ( $1 == prepare || $1 == restore || $1 == recover || $1 == check ) ]] || exit 2
lock=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)live-airpods-lifecycle.lock
zmodload zsh/system
if [[ -e "$lock" || -L "$lock" ]]; then
    [[ -O "$lock" && -f "$lock" && ! -L "$lock" && "$(/usr/bin/stat -f %l "$lock")" == 1 ]] || exit 2
else
    (set -C; : >"$lock")
fi
zsystem flock -t 1 "$lock" || { print 'Another change is in progress.'; exit 2; }
if [[ "$1" == prepare || "$1" == check ]]; then
    # Power verifies the login program, receipt and signature. Bind both
    # subsequent idle checks to the same live launchd process.
    report=$(/bin/zsh -f ./Power.command check)
    re='Login start: on\. Monitor: running \(pid ([1-9][0-9]{0,8})\)\.$'
    if ! [[ "$report" =~ $re ]]; then
        print -u2 'Turn on monitoring and wait for Live playback to stop.'
        exit 2
    fi
    export HR_EXPECTED_PID="$match[1]"
fi
[[ ! -L ./SingleOutput && -x ./SingleOutput ]] || exit 2
print -r -- '@OUTPUT@  SingleOutput' | /usr/bin/shasum -a 256 -c - >/dev/null
/usr/bin/codesign --verify --strict --all-architectures ./SingleOutput
./SingleOutput "--$1"
