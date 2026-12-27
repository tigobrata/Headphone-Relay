#!/bin/zsh -f
# Persistent per-user Off/On for the base monitor only. Usage: Power.command off|on|check
# Moves only the receipt-verified login item between LaunchAgents and Paused.plist. Never deletes user files.
# check: read-only preflight of a validated install, parked or running (exit 0 valid, 2 refused).
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
recording="$HOME/Library/Application Support/Headphone Relay Universal/recording-mode"
if [[ -e "$recording" || -L "$recording" ]]; then
    print -ru2 -- 'Finish recording and choose Restore in Headphone Relay first.'
    exit 2
fi
err(){ print -ru2 -- "$1"; exit "${2:-2}"; }
[[ $# == 1 && ( $1 == off || $1 == on || $1 == check ) ]] || err 'Usage: Power.command off|on|check'
mode=$1
[[ $EUID != 0 && $UID == $EUID ]] || err 'Run as the signed-in user.'
[[ $HOME == /?* && $HOME != */ && $HOME != *$'\n'* && $HOME != *\\* && -d $HOME && -O $HOME ]] ||
    err 'Unsupported home folder. Nothing was changed.'
label=local.hr-universal-stereo
dom=gui/$UID
svc=$dom/$label
lib=$HOME/Library
agents=$lib/LaunchAgents
dir="$lib/Application Support/Headphone Relay Universal"
agent=$agents/$label.plist
parked=$dir/Paused.plist
receipt=$dir/installed-by-live-airpods
app="$dir/Live AirPods.app"
exe=$app/Contents/MacOS/LiveAirPods
tmp=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)
pause=${tmp}hr-universal-monitor.pause
state=${tmp}hr-universal-monitor.state
states='connecting recording|recording direct|check recording route|retrying|paused for handoff|yielding to headset microphone|awaiting stereo AirPods|awaiting Live|shared bus blocked|check BlackHole|virtual input unavailable|output changed|playing|idle, AirPods released'
changed='The Live AirPods installation is missing or has changed. Nothing was changed.'
here(){ [[ -e $1 || -L $1 ]]; }
folder(){ [[ -d $1 && ! -L $1 && -O $1 ]]; }
plain(){ [[ -f $1 && ! -L $1 && -O $1 && "$(/usr/bin/stat -f %l "$1")" == 1 ]]; }
vol(){ /usr/bin/stat -f %d "$1"; }
loaded(){ /bin/launchctl print "$svc" >/dev/null 2>&1; }
field(){ /bin/launchctl print "$svc" 2>/dev/null | /usr/bin/awk -v k="$1" '!n && $1 == k && $2 == "=" {sub(/^[^=]*= /, ""); print; n = 1}'; }
ours(){ [[ "$(field program)" == "$exe" ]]; }
gone(){ local i; for i in {1..50}; do loaded || return 0; /bin/sleep 0.2; done; return 1; }
# Receipt lines keep the original agent path, so a parked copy is hashed against "$agent".
sums(){
    local a b
    a=$(/usr/bin/shasum -a 256 <"$exe") && b=$(/usr/bin/shasum -a 256 <"$1") || return 1
    print -r -- "${a%% *}  $exe"$'\n'"${b%% *}  $agent" | /usr/bin/cmp -s - "$receipt"
}
valid(){
    plain "$1" && sums "$1" &&
    [[ "$(/usr/bin/plutil -extract Label raw -o - "$1" 2>/dev/null)" == "$label" &&
       "$(/usr/bin/plutil -extract ProgramArguments.0 raw -o - "$1" 2>/dev/null)" == "$exe" ]]
}
running(){
    local i p
    for i in {1..75}; do
        p=$(field pid) || p=''
        if [[ -n $p && $p == <-> ]] && ours && plain "$state" && /usr/bin/grep -Eq "^$p ($states)\$" "$state"; then
            /bin/sleep 1
            if [[ "$(field pid)" == "$p" ]] && ours; then return 0; fi
        fi
        /bin/sleep 0.2
    done
    return 1
}

folder "$lib" && folder "${dir:h}" && folder "$dir" && folder "$app" && folder "$app/Contents" &&
    folder "$app/Contents/MacOS" && plain "$receipt" && plain "$exe" && [[ -x $exe && $tmp == /*/ ]] || err "$changed"
if here "$agents"; then folder "$agents" || err "$changed"; fi
if here "$agent" && here "$parked"; then err 'Both the login item and Paused.plist exist. Nothing was changed. This needs manual review.'
elif here "$agent"; then cur=$agent
elif here "$parked"; then cur=$parked
else err "$changed"; fi
valid "$cur" || err 'The login item or app differs from the install receipt. Nothing was changed.'
was=0
if loaded; then
    was=1
    ours || err 'Another program is loaded under the Live AirPods label. Nothing was changed.'
fi
base=$agents; here "$agents" || base=$lib
[[ "$(vol "$base")" == "$(vol "$dir")" ]] || err 'LaunchAgents is on another volume. Nothing was changed.'
signed(){ /usr/bin/codesign --verify --strict --all-architectures "$app" 2>/dev/null; }
pauseok(){ ! here "$pause" || { folder "${tmp%/}" && plain "$pause" && [[ "$(/usr/bin/stat -f %z "$pause")" == 6  ]] && print -r -- pause | /usr/bin/cmp -s - "$pause"; }; }

if [[ $mode == check ]]; then
    signed || err 'The installed app failed its signature check.'
    pauseok || err 'An unrecognized handoff pause file is in the temporary folder.'
    if [[ $cur == $agent ]]; then login=on; else login=off; fi
    run=stopped
    if (( was )); then
        p=$(field pid) || p=''
        if [[ -n $p && $p == <-> ]]; then run="running (pid $p)"; else run='loaded, not running'; fi
    fi
    print -r -- "Live AirPods installation verified. Login start: $login. Monitor: $run."
    exit 0
fi

if [[ $mode == off ]]; then
    trap 'err "Interrupted. Run Off again to finish." 1' INT TERM HUP
    /bin/launchctl disable "$svc" || err 'Could not turn off the login start. Nothing else was changed.' 1
    if (( was )); then
        /bin/launchctl bootout "$svc" 2>/dev/null || true
        gone || err 'The monitor is busy and still stopping. It will not start at login. Run Off again.' 1
    fi
    if [[ $cur == $agent ]]; then
        /bin/mv -n "$agent" "$parked" || true
        ! here "$agent" && valid "$parked" ||
            err 'The monitor is stopped and will not start at login, but the login item could not be set aside. Run Off again.' 1
    fi
    if loaded; then err 'Something started the monitor again. Run Off again.' 1; fi
    trap - INT TERM HUP
    # Normal shutdown restores the route in the monitor. Complete the same
    # verified transaction here if launchd had to terminate it early.
    if here "$dir/auto-recording"; then
        recovery="${0:A:h}/SingleOutput"
        [[ -x "$recovery" && ! -L "$recovery" ]] &&
            [[ "$(/usr/bin/shasum -a 256 <"$recovery" | /usr/bin/awk '{print $1}')" == '@OUTPUT@' ]] &&
            /usr/bin/codesign --verify --strict --all-architectures "$recovery" &&
            "$recovery" --release-automatic && ! here "$dir/auto-recording" ||
            err 'The monitor stopped. Use Settings → Maintenance to recover the recording route.' 1
    fi
    if [[ $was == 0 && $cur == $parked ]]; then print 'Live AirPods is already off.'; exit 0; fi
    print 'Live AirPods is off and stays off after login. Live stays silent on the Live AirPods output until you turn it on.'
    print 'Preferences, saved versions, the app, Live and BlackHole were left alone.'
    exit 0
fi

signed || err 'The installed app failed its signature check. Nothing was changed.'
pauseok || err 'An unrecognized handoff pause file is in the temporary folder. Nothing was changed.'
if [[ $cur == $parked ]] && ! here "$agents"; then
    /bin/mkdir "$agents" || err 'Could not create LaunchAgents. Nothing else was changed.'
fi
# Failed startup returns to the same verified Off state; never removes the plist.
rollback(){
    trap - INT TERM HUP
    /bin/launchctl disable "$svc" 2>/dev/null || true
    if loaded; then /bin/launchctl bootout "$svc" 2>/dev/null || true; fi
    gone || err 'The monitor did not start correctly and is still loaded. It will not start at login. Run Off.' 1
    if here "$agent" && ! here "$parked"; then /bin/mv -n "$agent" "$parked" || true; fi
    ! here "$agent" && plain "$parked" ||
        err 'The monitor did not start and is stopped, but the login item could not be set aside. Run Off.' 1
    err "${1:-Interrupted.} The monitor was left off." 1
}
fail(){ if (( was )); then err "$1 The loaded monitor was not stopped." 1; else rollback "$1"; fi; }
if (( was )); then trap 'err "Interrupted. Run On again." 1' INT TERM HUP; else trap rollback INT TERM HUP; fi
if here "$pause"; then /bin/unlink "$pause" || fail 'Could not clear the handoff pause.'; fi
if [[ $cur == $parked ]]; then
    /bin/mv -n "$parked" "$agent" || true
    ! here "$parked" && valid "$agent" || fail 'Could not restore the login item.'
fi
/bin/launchctl enable "$svc" || fail 'Could not allow the monitor to start at login.'
if ! loaded; then /bin/launchctl bootstrap "$dom" "$agent" 2>/dev/null || true; fi
running || fail 'The monitor did not reach a normal running state. Check BlackHole 2ch, then try On again.'
trap - INT TERM HUP
now=$(/usr/bin/awk 'NR == 1 {sub(/^[0-9]+ /, ""); print}' "$state" 2>/dev/null) || now=''
if [[ $was == 1 && $cur == $agent ]]; then print 'Live AirPods is already on.'; else print 'Live AirPods is on and starts at login.'; fi
print -r -- "Monitor: $now"
exit 0
