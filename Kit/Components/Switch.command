#!/bin/zsh -f
# One lifecycle lock for setup, retry, On and Off. Only setup can request
# administrator consent. Check is read-only. Exit 4 requires setup.
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
say(){ print -ru2 -- "$1"; }
err(){ say "$1"; print -r -- unknown; exit "${2:-2}"; }
recording="$HOME/Library/Application Support/Headphone Relay Universal/recording-mode"
recorded(){ [[ -e $recording || -L $recording ]]; }
[[ $# == 1 && ( $1 == on || $1 == off || $1 == setup || $1 == check ) ]] || err 'Usage: Switch.command setup|on|off|check'
mode=$1
[[ $EUID != 0 && $UID == $EUID ]] || err 'Run as the signed-in user. Nothing was changed.'
[[ $HOME == /?* && $HOME != */ && $HOME != *$'\n'* && $HOME != *\\* && -d $HOME && -O $HOME ]] ||
    err 'Unsupported home folder. Nothing was changed.'
kit=${0:A:h}
power=$kit/Power.command
[[ -f $power && ! -L $power ]] || err 'Power.command is missing from this kit. Nothing was changed.'
label=local.hr-universal-stereo
gmlabels=(local.hr-universal-game-mode local.hr-universal-banner-filter)
dom=gui/$UID
lib=$HOME/Library
support="$lib/Application Support"
agents=$lib/LaunchAgents
dir="$support/Headphone Relay Universal"
agent=$agents/$label.plist
parked=$dir/Paused.plist
exe="$dir/Live AirPods.app/Contents/MacOS/LiveAirPods"
gm="$support/Headphone Relay Universal Game Mode"
automation="$kit/Optional/Live AirPods Game Mode"
observer=local.hr-universal-game-mode
watcher=$gm/Watcher
session="$gm/Live Session.app"
filter="$gm/Live Banner Filter.app"
guard=$filter/Contents/MacOS/BannerGuard
# Kept outside both install folders so Install and Enable never see it as an unknown leftover.
sw="$support/Headphone Relay Universal Switch"
mark=$sw/paused
tmp=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)
lock=${tmp}hr-universal-lifecycle.lock

here(){ [[ -e $1 || -L $1 ]]; }
folder(){ [[ -d $1 && ! -L $1 && -O $1 ]]; }
plain(){ [[ -f $1 && ! -L $1 && -O $1 && "$(/usr/bin/stat -f %l "$1")" == 1 ]]; }
plist(){ /usr/bin/plutil -extract "$1" raw -o - "$2" 2>/dev/null; }
# The experimental helpers have different names, paths and device IDs.
# The shared BlackHole driver and Mac-wide preferences still need protection.
for existing in "$support/Live AirPods/Live AirPods.app" "$support/Live AirPods/recording-mode" \
    "$support/Live AirPods/auto-recording" "$support/Live AirPods/installed-by-live-airpods" \
    "$support/Live AirPods Game Mode/original" "$support/Live AirPods Game Mode/Watcher" \
    "$agents/local.live-airpods-stereo.plist" "$agents/local.live-airpods-game-mode.plist" \
    "$agents/local.live-airpods-banner-filter.plist" "$agents/local.headphonerelay.panel.plist"; do
    if here "$existing"; then
        err 'An earlier Headphone Relay installation is present. The experimental version left it untouched.' 6
    fi
done
if here "$dir/Live AirPods.app" && [[ "$(plist CFBundleShortVersionString "$dir/Live AirPods.app/Contents/Info.plist")" != 0.4.0 ]]; then
    err 'Another version of Headphone Relay is installed. This preview cannot manage its audio services.' 6
fi
if recorded; then err 'Finish recording and choose Restore in Headphone Relay first.' 3; fi
loaded(){ /bin/launchctl print "$dom/$1" >/dev/null 2>&1; }
field(){ /bin/launchctl print "$dom/$1" 2>/dev/null | /usr/bin/awk -v k="$2" '!n && $1 == k && $2 == "=" {sub(/^[^=]*= /, ""); print; n = 1}'; }
isdisabled(){
    /bin/launchctl print-disabled "$dom" 2>/dev/null |
        /usr/bin/awk -v l="\"$1\"" '$1 == l && $2 == "=>" && ($3 == "disabled" || $3 == "true") {f = 1} END {exit !f}'
}
gone(){ local i; for i in {1..50}; do loaded "$1" || return 0; /bin/sleep 0.2; done; return 1; }
up(){ local i; for i in {1..25}; do loaded "$1" && return 0; /bin/sleep 0.2; done; return 1; }
prog(){ if [[ $1 == local.hr-universal-game-mode ]]; then print -r -- "$watcher"; else print -r -- "$guard"; fi; }
paths(){
    local p
    folder "$lib" && folder "$support" || return 1
    for p in "$agents" "$gm" "$sw"; do if here "$p"; then folder "$p" || return 1; fi; done
}
# Same receipts Setup.zsh (observer) and Filter.zsh (banner filter) wrote at install time.
verified(){
    local a=$agents/$1.plist
    folder "$gm" && plain "$a" && [[ "$(plist Label "$a")" == "$1" && "$(plist ProgramArguments.0 "$a")" == "$(prog "$1")" ]] || return 1
    if [[ $1 == local.hr-universal-game-mode ]]; then
        plain "$gm/Launch.plist" && plain "$gm/original" && plain "$gm/receipts" && plain "$watcher" && [[ -x $watcher ]] &&
            folder "$session" && [[ "$(plist ProgramArguments.1 "$a")" == "$session" ]] && /usr/bin/cmp -s "$gm/Launch.plist" "$a" &&
            (cd "$gm" && /usr/bin/shasum -a 256 original Launch.plist) | /usr/bin/cmp -s - "$gm/receipts" &&
            /usr/bin/codesign --verify --strict "$watcher" 2>/dev/null &&
            /usr/bin/codesign --verify --strict "$session" 2>/dev/null || return 1
    else
        folder "$filter" && folder "$filter/Contents" && folder "$filter/Contents/MacOS" && plain "$guard" && [[ -x $guard ]] &&
            plain "$gm/filter-receipt" && /usr/bin/shasum -a 256 "$guard" "$a" | /usr/bin/cmp -s - "$gm/filter-receipt" &&
            /usr/bin/codesign --verify --strict "$filter" 2>/dev/null || return 1
    fi
    ! loaded "$1" || [[ "$(field "$1" program)" == "$(prog "$1")" ]]
}
# Sets installed=(verified add-on jobs that have a login item). Refuses anything changed or foreign.
survey(){
    local l
    installed=()
    for l in $gmlabels; do
        if here "$agents/$l.plist"; then
            verified "$l" || { say "The $l login job differs from its install receipt. Nothing was changed. See Settings → Maintenance."; return 1; }
            installed+=$l
        elif loaded "$l"; then
            say "$l is loaded without its login item. Nothing was changed. See Settings → Maintenance."
            return 1
        fi
    done
}
# Sets paused=(labels this switch disabled), validated against the two known labels.
readmark(){
    local l
    paused=()
    if ! here "$mark"; then return 0; fi
    folder "$sw" && plain "$mark" && [[ "$(/usr/bin/stat -f %z "$mark")" -le 128 ]] || return 1
    while IFS= read -r l || [[ -n $l ]]; do
        case $l in (local.hr-universal-game-mode|local.hr-universal-banner-filter) ;; (*) return 1 ;; esac
        if (( ${paused[(Ie)$l]} )); then return 1; fi
        paused+=$l
    done <"$mark"
    (( $#paused > 0 ))
}
writemark(){
    local l t keep=()
    for l in $gmlabels; do if (( ${argv[(Ie)$l]} )); then keep+=$l; fi; done
    if (( ! $#keep )); then
        if here "$mark"; then /bin/unlink "$mark" || return 1; fi
        if here "$sw"; then /bin/rmdir "$sw" 2>/dev/null || true; fi
        return 0
    fi
    if ! here "$sw"; then /bin/mkdir -m 700 "$sw" || return 1; fi
    folder "$sw" || return 1
    t=$(/usr/bin/mktemp "$sw/.paused.XXXXXXXX") || return 1
    if print -rl -- $keep >"$t" && /bin/mv -f "$t" "$mark"; then return 0; fi
    /bin/unlink "$t" 2>/dev/null || true
    return 1
}
monitor(){
    local p
    if plain "$agent" && ! here "$parked" && loaded "$label" &&
       [[ "$(field "$label" program)" == "$exe" && "$(field "$label" state)" == running ]]; then
        p=$(field "$label" pid) || p=''
        if [[ $p == [1-9]* && $p != *[^0-9]* ]]; then print on; fi
    elif plain "$parked" && ! here "$agent" && ! loaded "$label"; then
        print off
    fi
}
platform(){
    local v
    v=$(/usr/bin/sw_vers -productVersion) || return 1
    [[ ${v%%.*} == <-> && ${v%%.*} -ge 15 && "$(/usr/sbin/sysctl -n hw.optional.arm64 2>/dev/null)" == 1 ]]
}
configured(){
    [[ "$(plist CFBundleShortVersionString "$dir/Live AirPods.app/Contents/Info.plist")" == 0.4.0 ]] &&
    (( ${installed[(Ie)$observer]} )) && platform &&
    /usr/bin/cmp -s "$automation/Payload/Watcher" "$watcher" &&
    [[ "$(/bin/sh "$automation/Payload/Policy.sh" read 2>/dev/null)" == 'false false' ]]
}
alive(){
    local file=${tmp}hr-universal-gm.state pid now
    ! isdisabled "$observer" && [[ "$(field "$observer" state)" == running ]] || return 1
    pid=$(field "$observer" pid) || return 1
    [[ $pid == <-> && $pid -gt 1 ]] && plain "$file" && [[ "$(/usr/bin/stat -f %z "$file")" -lt 512 ]] || return 1
    now=$(/bin/date +%s) || return 1
    /usr/bin/awk -v pid="$pid" -v now="$now" 'NR==1 && $1==pid && $2~/^[0-9]+$/ && now>=$2 && now-$2<=22 && NF>2 && $3!="Stopped." {ok=1} END{exit !(ok && NR==1)}' "$file"
}
# On means the observer can request Game Mode. Only the live signal
# indicates that macOS has actually engaged it.

current(){
    local m l
    now=unknown
    paths || { say 'A linked or unexpected Live AirPods folder needs manual review.'; return 0; }
    /bin/zsh -f "$power" check >/dev/null || return 0
    readmark || { say 'The switch record is unrecognized. See Settings → Maintenance.'; return 0; }
    survey || return 0
    m=$(monitor)
    if [[ $m == on ]] && ! here "$mark"; then
        if configured && alive; then now=on; else now=setup; fi
    elif [[ $m == off ]]; then
        if here "$dir/auto-recording"; then return 0; fi
        for l in $gmlabels; do if loaded "$l"; then return 0; fi; done
        for l in $installed; do if ! isdisabled "$l"; then return 0; fi; done
        if configured && (( ${paused[(Ie)$observer]} )); then now=off; else now=setup; fi
    fi
}
if [[ $mode == check ]]; then
    current
    print -r -- "$now"
    if [[ $now == unknown ]]; then exit 2; fi
    if [[ $now == setup ]]; then exit 4; fi
    exit 0
fi

# ---- Preflight for on/off: same lock and recording exclusion as Manage; nothing changes before the trap.
[[ $tmp == /*/ ]] && folder "${tmp%/}" || err 'Unsupported temporary folder. Nothing was changed.'
zmodload zsh/system || err 'File locking is unavailable. Nothing was changed.'
if here "$lock"; then plain "$lock" || err 'An unrecognized lock file is in the temporary folder. Nothing was changed.'; else : >>"$lock"; fi
zsystem flock -t 1 "$lock" 2>/dev/null || err 'Another Live AirPods task is running. Wait for it to finish, then try again. Nothing was changed.'
paths || err 'A linked or unexpected Live AirPods folder needs manual review. Nothing was changed.'
readmark || err 'The switch record is unrecognized. Nothing was changed. See Settings → Maintenance.'
survey || err 'Nothing was changed.'

pause_all(){
    local l rc=0 want=()
    readmark && survey || return 1
    trap 'err "Interrupted. Run Off again to finish." 1' INT TERM HUP
    rc=0
    /bin/zsh -f "$power" off >&2 || rc=$?
    if (( rc )); then err 'The monitor was not turned off (see above). The Game Mode jobs were not changed.' $rc; fi
    want=($paused)
    for l in $installed; do
        if (( ${want[(Ie)$l]} )); then continue; fi
        # Never re-enable a job disabled by someone else, even if it is still running.
        if ! isdisabled "$l"; then want+=$l; fi
    done
    # Record first, so an interrupted Off is finished by Off and undone by On.
    writemark $want || err 'The monitor is off, but the switch record could not be saved. Game Mode jobs were not changed. Run Off again.' 1
    for l in $installed; do
        if (( ${want[(Ie)$l]} )); then /bin/launchctl disable "$dom/$l" || err "The monitor is off. Could not stop $l from starting at login. Run Off again." 1; fi
        if loaded "$l"; then /bin/launchctl bootout "$dom/$l" 2>/dev/null || true; fi
        gone "$l" || err "The monitor is off. $l is still stopping and will not start at login. Run Off again." 1
    done
    trap - INT TERM HUP
    return 0
}
if [[ $mode == off ]]; then
    pause_all || err 'Review the installed helpers before retrying Off.' 1
    ! here "$dir/auto-recording" || err 'The direct route still needs recovery. Check Settings → Maintenance.' 1
    say 'Headphone Relay is off and stays off after login. Setup approvals and Game Mode preferences are saved.'
    current
    if [[ $now == off || $now == setup && "$(monitor)" == off ]]; then print off; exit 0; fi
    err 'Off could not be verified. Run Off again.' 1
fi

platform || err 'Automatic Game Mode requires an Apple silicon Mac with macOS 15 or later. Live itself can run under Rosetta.'
if isdisabled "$observer" && ! (( ${paused[(Ie)$observer]} )); then
    err 'The Game Mode login helper was disabled outside Headphone Relay. Allow it in Login Items, then finish setup.'
fi
if [[ $mode == setup ]]; then
    if here "$watcher" && ! /usr/bin/cmp -s "$automation/Payload/Watcher" "$watcher"; then
        err 'A different Game Mode helper is installed. The preview left it alone.' 6
    fi
    /bin/zsh -f "$kit/MenuBar.zsh" check >&2 || err "Check the menu bar login item before setup."
    rc=0
    /bin/zsh -f "$kit/Stage.zsh" --park >&2 || rc=$?
    if (( rc == 5 )); then exit 5; fi
    if (( rc )); then err 'Setup is incomplete. Resolve the issue above and try again.' 1; fi
else
    /bin/zsh -f "$power" check >/dev/null || err 'Check the monitor installation.'
    configured || err 'Finish setup in Headphone Relay to enable Game Mode and recording protection.' 4
fi
before=$(monitor)
[[ $before == on || $before == off ]] || err 'The monitor state could not be verified. Try Off first.'
abort_start(){
    trap - INT TERM HUP
    if [[ $before == off ]]; then
        pause_all || err 'Check the installed services and retry Off.' 1
    fi
    err "$1" 1
}
trap 'abort_start "Interrupted. Finish setup to retry."' INT TERM HUP
# Restore only jobs disabled by our switch. Keep the pause record intact
# until both the observer and the monitor have started.
for l in $paused; do
    if (( ${installed[(Ie)$l]} )); then
        verified "$l" || abort_start "The installation of $l changed."
        /bin/launchctl enable "$dom/$l" || abort_start "Could not enable $l."
        if ! loaded "$l"; then /bin/launchctl bootstrap "$dom" "$agents/$l.plist" 2>/dev/null || true; fi
        up "$l" || abort_start "Could not start $l."
    elif ! here "$agents/$l.plist" && ! loaded "$l"; then
        /bin/launchctl enable "$dom/$l" || abort_start "Could not clear the pause for $l."
    else
        abort_start 'The login items changed. Retry setup.'
    fi
done
if [[ $mode == setup ]]; then
    /bin/zsh -f "$automation/Enable.command" >&2 || abort_start 'Game Mode setup did not finish. Retry setup to continue.'
fi
survey && configured || abort_start 'Game Mode setup could not be verified.'
for i in {1..20}; do if alive; then break; fi; /bin/sleep 0.2; done
alive || abort_start 'No response from the Game Mode helper. Check Login Items and finish setup.'
/bin/zsh -f "$power" on >&2 || abort_start 'The monitor did not start.'
writemark || abort_start 'Could not finish saving the switch state.'
current
[[ $now == on ]] || abort_start 'Could not verify the audio monitor and Game Mode together.'
trap - INT TERM HUP
if [[ $mode == setup ]]; then
    /bin/zsh -f "$kit/MenuBar.zsh" install >&2 || err 'Audio is on. The menu bar item could not be saved for login. Open Headphone Relay from Applications to use the switch.' 1
fi
print on
exit 0
