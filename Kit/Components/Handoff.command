#!/bin/zsh -f
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
set -eu
umask 077
recording="$HOME/Library/Application Support/Headphone Relay Universal/recording-mode"
if [[ -e "$recording" || -L "$recording" ]]; then
    print -ru2 -- 'Finish recording and choose Restore in Headphone Relay first.'
    exit 2
fi
dir=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)
file="$dir/hr-universal-monitor.pause"
if ! /bin/launchctl print gui/$(id -u)/local.hr-universal-stereo >/dev/null 2>&1; then
    print 'Live AirPods is not running.'
    exit 1
fi
if [[ -e "$file" || -L "$file" ]]; then
    [[ -f "$file" && ! -L "$file" && -O "$file" && "$(/usr/bin/stat -f %l "$file")" == 1 ]] &&
        print -r -- pause | /usr/bin/cmp -s - "$file" || { print 'Unrecognized pause file. Preserved.'; exit 2; }
    /bin/unlink "$file"
    print 'Live can play again when the AirPods are selected on this Mac.'
elif [[ -f "$dir/hr-universal-monitor.state" ]] && /usr/bin/grep -q 'awaiting stereo AirPods' "$dir/hr-universal-monitor.state"; then
    print 'The AirPods are already released. Choose them in Mac Sound to resume.'
else
    set -C
    print 'pause' > "$file"
    print 'Live is yielding the AirPods. Select them on your iPhone.'
    print 'After switching away and back to the Mac the monitor resumes automatically.'
    print 'If you stay on the Mac, run Handoff again to resume.'
fi
