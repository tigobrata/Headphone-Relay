#!/bin/zsh -f
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
cd "${0:A:h}/Payload"
svc="gui/$(/usr/bin/id -u)/local.hr-universal-game-mode"
ready=0
if /bin/launchctl print "$svc" 2>/dev/null | /usr/bin/grep -E '^[[:space:]]*state = running$' >/dev/null; then
    ready=1
    print 'The automatic observer is running.'
else
    print 'The automatic observer is off. This is a read-only check.'
fi
print -r -- '@WATCHER@  Watcher' | /usr/bin/shasum -a 256 -c - >/dev/null
/usr/bin/codesign --verify --strict Watcher
predicate='process == "coreaudiod" AND subsystem == "com.apple.bluetooth" AND (eventMessage CONTAINS[c] "In ear-Latency change" OR eventMessage CONTAINS[c] "Device In ear delay")'
if [[ $# == 1 && "$1" == --now ]]; then
    ./Watcher --check
    print 'Recent Bluetooth history across the Mac over the last ten minutes'
    window=(--last 10m)
elif [[ $# == 0 ]]; then
    print 'For 25 seconds, play Live through the AirPods for about 12 seconds, then stop.'
    print 'Keep other Bluetooth audio devices idle. This test never presses Play or changes any output.'
    start=$(/bin/date '+%Y-%m-%d %H:%M:%S')
    ./Watcher --observe
    window=(--start "$start")
    print 'Bluetooth events during this check'
else
    exit 2
fi
if ! /usr/bin/log show --style compact --info "${window[@]}" --predicate "$predicate" | /usr/bin/awk -f delay.awk; then
    print 'macOS did not grant access to this part of the system log. Link delay unknown.'
fi
if ((ready)); then
    record="$("/usr/bin/getconf" DARWIN_USER_TEMP_DIR)hr-universal-gm.state"
    if [[ -f "$record" && -O "$record" && ! -L "$record" ]]; then
        /usr/bin/awk -v now="$(/bin/date +%s)" 'NR==1 && $2 ~ /^[0-9]+$/ && now >= $2 && now-$2 <= 15 {sub(/^[0-9]+ [0-9]+ /,""); print "Latest observer update   " $0}' "$record"
    fi
fi
print 'Compare a fresh delay while Live is playing with the value while idle on the same pair.'
print 'Game Mode alone cannot prove a reduction. The log describes Bluetooth, excluding Live, plug-ins and much of the audio path.'
