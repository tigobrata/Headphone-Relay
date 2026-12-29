#!/bin/zsh -f
# One lifecycle lock for setup, retry, On and Off. Only setup actions can request
# administrator consent. Check is read-only. Exit 4 requires setup.
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
say(){ print -ru2 -- "$1"; }
err(){ say "$1"; print -r -- unknown; exit "${2:-2}"; }
recording="$HOME/Library/Application Support/Live AirPods/recording-mode"
recorded(){ [[ -e $recording || -L $recording ]]; }
if recorded; then err 'Finish recording and choose Restore in Headphone Relay first.' 3; fi
[[ $# == 1 && $1 == (on|off|setup|native|add|live-only|check|status|automatic|ableton|universal) ]] || err 'Use the Headphone Relay switch.'
mode=$1
installMode=''
case $mode in
    (add) installMode=automatic; mode=setup ;;
    (live-only) installMode=ableton; mode=setup ;;
esac
[[ $EUID != 0 && $UID == $EUID ]] || err 'Run as the signed-in user. Nothing was changed.'
[[ $HOME == /?* && $HOME != */ && $HOME != *$'\n'* && $HOME != *\\* && -d $HOME && -O $HOME ]] ||
    err 'Unsupported home folder. Nothing was changed.'
kit=${0:A:h}
power=$kit/Power.command
[[ -f $power && ! -L $power ]] || err 'Power.command is missing from this kit. Nothing was changed.'
label=local.live-airpods-stereo
gmlabels=(local.live-airpods-game-mode local.live-airpods-banner-filter)
dom=gui/$UID
lib=$HOME/Library
support="$lib/Application Support"
agents=$lib/LaunchAgents
dir="$support/Live AirPods"
agent=$agents/$label.plist
parked=$dir/Paused.plist
exe="$dir/Live AirPods.app/Contents/MacOS/LiveAirPods"
gm="$support/Live AirPods Game Mode"
automation="$kit/Optional/Live AirPods Game Mode"
observer=local.live-airpods-game-mode
watcher=$gm/Watcher
session="$gm/Live Session.app"
filter="$gm/Live Banner Filter.app"
guard=$filter/Contents/MacOS/BannerGuard
# Kept outside both install folders so Install and Enable never see it as an unknown leftover.
sw="$support/Headphone Relay Switch"
mark=$sw/paused
preference=$sw/mode
tmp=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)
lock=${tmp}live-airpods-lifecycle.lock
# Explicit setup may replace only a known earlier Watcher, up to 37.11.
wnew="$automation/Payload/Watcher"
wwant='@WATCHER@'
wold=(7b78235caa0e9c52b9cd812ea48e605c5297ecf57b56b8a2396a88dbdd4df51c c1b728ea276124bd4b34413f3fa732096e99b8dbec1b3255cfdc4fa592e6d3e3 670e82bafec36d95a982d0fe9f4923b14d2f572f5892fcb320122ec9757b77b0 788c4efae3504783fcc166318920cee822cc193886b47c2b8627cab25d5e98a0)
wbusy='Stop playback and recording and wait for Live to release the AirPods, then choose Set Up again.'

here(){ [[ -e $1 || -L $1 ]]; }
folder(){ [[ -d $1 && ! -L $1 && -O $1 ]]; }
plain(){ [[ -f $1 && ! -L $1 && -O $1 && "$(/usr/bin/stat -f %l "$1")" == 1 ]]; }
plist(){ /usr/bin/plutil -extract "$1" raw -o - "$2" 2>/dev/null; }
digest(){ local h; h=$(/usr/bin/shasum -a 256 <"$1") || return 1; print -r -- "${h%% *}"; }
vol(){ /usr/bin/stat -f %d "$1"; }
loaded(){ /bin/launchctl print "$dom/$1" >/dev/null 2>&1; }
field(){ /bin/launchctl print "$dom/$1" 2>/dev/null | /usr/bin/awk -v k="$2" '!n && $1 == k && $2 == "=" {sub(/^[^=]*= /, ""); print; n = 1}'; }
isdisabled(){
    /bin/launchctl print-disabled "$dom" 2>/dev/null |
        /usr/bin/awk -v l="\"$1\"" '$1 == l && $2 == "=>" && ($3 == "disabled" || $3 == "true") {f = 1} END {exit !f}'
}
gone(){ local i; for i in {1..50}; do loaded "$1" || return 0; /bin/sleep 0.2; done; return 1; }
up(){ local i; for i in {1..25}; do loaded "$1" && return 0; /bin/sleep 0.2; done; return 1; }
prog(){ if [[ $1 == local.live-airpods-game-mode ]]; then print -r -- "$watcher"; else print -r -- "$guard"; fi; }
paths(){
    local p
    folder "$lib" && folder "$support" || return 1
    for p in "$agents" "$gm" "$sw" "$dir"; do if here "$p"; then folder "$p" || return 1; fi; done
}
# Same receipts Setup.zsh (observer) and Filter.zsh (banner filter) wrote at install time.
verified(){
    local a=$agents/$1.plist
    folder "$gm" && plain "$a" && [[ "$(plist Label "$a")" == "$1" && "$(plist ProgramArguments.0 "$a")" == "$(prog "$1")" ]] || return 1
    if [[ $1 == local.live-airpods-game-mode ]]; then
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
        case $l in (local.live-airpods-game-mode|local.live-airpods-banner-filter) ;; (*) return 1 ;; esac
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
    [[ $v == <->(|.<->|.<->.<->) && ${v%%.*} -ge 14 && "$(/usr/sbin/sysctl -n hw.optional.arm64 2>/dev/null)" == 1 ]] || return 1
    osmajor=${v%%.*}
}
# An existing 37.12–50.2 observer has the same lease protocol, but needs macOS 15.
# Keep that exact, verified installation on newer systems, including Mac-only setups.
current_watcher(){ plain "$watcher" && [[ "$(digest "$watcher")" == "$wwant" ]]; }
bundled_watcher(){
    plain "$wnew" && [[ ! -L $kit/Optional && ! -L $automation && ! -L $automation/Payload &&
        -x $wnew && "$(digest "$wnew")" == "$wwant" ]] &&
        /usr/bin/codesign --verify --strict "$wnew" 2>/dev/null
}
compatible_watcher(){
    current_watcher && return 0
    [[ $osmajor -ge 15 ]] && plain "$watcher" &&
        [[ "$(digest "$watcher")" == 90e9c5c9461d3b6d38151c9ba0ea4f668f26155405d7189c9a6af064f07df312 ]]
}
# Detect the integration from installed files, never from a saved preference.
# Partial installs and an orphaned job must go through Power.command verification.
profile(){
    integration=native
    if here "$dir/installed-by-live-airpods" || here "$dir/Live AirPods.app" || here "$parked" || here "$agent" || loaded "$label"; then
        integration=live
    elif here "$dir/auto-recording"; then return 1; fi
    selection=automatic
    pending=0
    if here "$preference"; then
        plain "$preference" && [[ "$(/usr/bin/stat -f %Lp "$preference")" == 600 && "$(/usr/bin/stat -f %z "$preference")" -le 16 ]] || return 1
        selection=$(<"$preference")
        [[ $selection == (automatic|ableton|universal|mac-automatic|mac-universal) ]] && print -r -- "$selection" | /usr/bin/cmp -s - "$preference" || return 1
        # The previous Mac-only choice remains committed until optional setup
        # finishes. A verified parked monitor may be waiting for a retry.
        if [[ $selection == mac-* ]]; then
            selection=${selection#mac-}
            if [[ $integration == live ]]; then pending=1; fi
        fi
    elif [[ $integration == live ]]; then
        # Older installs stay Live-only unless the user already opted into global requests.
        local old=$dir/universal.enabled
        if ! plain "$old" || [[ -s $old || "$(/usr/bin/stat -f %Lp "$old")" != 600 ]]; then selection=ableton; fi
    fi
    [[ $integration == live || $selection != ableton ]]
}
saveprofile(){
    local t value=$1
    if [[ $integration == native || $pending == 1 ]]; then value=mac-$value; fi
    if ! here "$sw"; then /bin/mkdir -m 700 "$sw" || return 1; fi
    folder "$sw" && { ! here "$preference" || plain "$preference"; } || return 1
    t=$(/usr/bin/mktemp "$sw/.mode.XXXXXXXX") || return 1
    if print -r -- "$value" >"$t" && /bin/mv -f "$t" "$preference"; then return 0; fi
    /bin/unlink "$t" 2>/dev/null || true
    return 1
}
routing(){ [[ $integration == live && $pending == 0 && $selection != universal ]]; }
configured(){
    if [[ $integration == live ]]; then
        [[ "$(plist CFBundleShortVersionString "$dir/Live AirPods.app/Contents/Info.plist")" == 0.3.7 ]] &&
        [[ "$(plist CFBundleVersion "$dir/Live AirPods.app/Contents/Info.plist")" == 37.17 ]] || return 1
    fi
    (( ${installed[(Ie)$observer]} )) && platform && compatible_watcher &&
    [[ "$(/bin/sh "$automation/Payload/Policy.sh" read 2>/dev/null)" == 'false false' ]]
}
alive(){
    local file=${tmp}live-audio-gm.state pid now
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
    profile || { say 'The operating mode could not be verified.'; return 0; }
    if [[ $integration == live ]]; then /bin/zsh -f "$power" check >/dev/null || return 0; fi
    readmark || { say 'The switch record is unrecognized. See Settings → Maintenance.'; return 0; }
    survey || return 0
    m=off
    if [[ $integration == live ]]; then m=$(monitor); fi
    if ! routing && ! here "$mark"; then
        [[ $m == off ]] && ! here "$dir/auto-recording" || return 0
        if configured && alive; then now=on; else now=setup; fi
    elif [[ $m == on ]] && ! here "$mark"; then
        if configured && alive; then now=on; else now=setup; fi
    elif [[ $m == off ]]; then
        if here "$dir/auto-recording"; then return 0; fi
        for l in $gmlabels; do if loaded "$l"; then return 0; fi; done
        for l in $installed; do if ! isdisabled "$l"; then return 0; fi; done
        if configured && (( ${paused[(Ie)$observer]} )); then now=off; else now=setup; fi
    fi
}
if [[ $mode == check || $mode == status ]]; then
    current
    if [[ $mode == status && $now == (on|off) ]]; then
        exposed=$integration
        if (( pending )); then exposed=native; fi
        print -r -- "$now $selection $exposed"
    else print -r -- "$now"; fi
    if [[ $now == unknown ]]; then exit 2; fi
    if [[ $now == setup ]]; then exit 4; fi
    exit 0
fi

# ---- Preflight for on/off: same lock and recording exclusion as Manage; nothing changes before the trap.
[[ $tmp == /*/ ]] && folder "${tmp%/}" || err 'Unsupported temporary folder. Nothing was changed.'
zmodload zsh/system || err 'File locking is unavailable. Nothing was changed.'
if here "$lock"; then plain "$lock" || err 'An unrecognized lock file is in the temporary folder. Nothing was changed.'; else : >>"$lock"; fi
zsystem flock -t 1 "$lock" 2>/dev/null || err 'Another Live AirPods task is running. Wait for it to finish, then try again. Nothing was changed.'
if recorded; then err 'Finish recording and choose Restore in Headphone Relay first.' 3; fi
if [[ $mode == native ]] && folder "$lib" && ! here "$support"; then /bin/mkdir -m 700 "$support"; fi
paths || err 'A linked or unexpected Live AirPods folder needs manual review. Nothing was changed.'
readmark || err 'The switch record is unrecognized. Nothing was changed. See Settings → Maintenance.'
survey || err 'Nothing was changed.'
profile || err 'The operating mode could not be verified. No changes were made.'
if [[ $mode == native && $integration != native ]]; then err 'Check the existing Ableton setup first.'; fi
if [[ -n $installMode ]]; then
    current
    [[ $now == on && ( $integration == native || $pending == 1 ) ]] || err 'Check the current setup before adding Ableton.'
    previousMode=$selection
fi

# No mode selection can turn a stopped relay on. Keep the global helper
# running across route changes, and commit only after the monitor agrees.
if [[ $mode == (automatic|ableton|universal) ]]; then
    current
    [[ $now == (on|off) ]] || err 'Check setup before changing the operating mode.'
    if [[ $mode == ableton && ( $integration != live || $pending == 1 ) ]]; then err 'Set up Ableton first.'; fi
    if [[ $mode == $selection ]]; then exit 0; fi
    old=$selection
    oldPower=off
    if routing; then oldPower=on; fi
    selection=$mode
    newPower=off
    if routing; then newPower=on; fi
    rollback(){
        trap '' INT TERM HUP
        if [[ $nowBefore == on && $oldPower != $newPower ]]; then
            /bin/zsh -f "$power" "$oldPower" >&2 || err 'Check the Live output and retry setup.' 1
        fi
        saveprofile "$old" || err 'Check the operating mode in Settings.' 1
        err 'Could not change mode. The previous mode was restored.' 1
    }
    nowBefore=$now
    trap rollback INT TERM HUP
    if [[ $oldPower != $newPower ]]; then
        ! here "$dir/auto-recording" && ! here "${tmp}live-airpods-monitor.pause" || err 'Stop recording or resume on the Mac before changing the Live output.'
        if [[ $now == on ]]; then /bin/zsh -f "$power" "$newPower" >&2 || rollback; fi
    fi
    saveprofile "$mode" || rollback
    current
    [[ $now == "$nowBefore" && $selection == "$mode" ]] || rollback
    trap - INT TERM HUP
    exit 0
fi

pause_all(){
    local l rc=0 want=()
    readmark && survey || return 1
    trap 'err "Interrupted. Run Off again to finish." 1' INT TERM HUP
    rc=0
    if [[ $integration == live ]]; then /bin/zsh -f "$power" off >&2 || rc=$?; fi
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

platform || err 'Automatic Game Mode requires an Apple silicon Mac with macOS Sonoma 14 or later. Live itself can run under Rosetta.'
if isdisabled "$observer" && ! (( ${paused[(Ie)$observer]} )); then
    err 'The Game Mode login helper was disabled outside Headphone Relay. Allow it in Login Items, then finish setup.'
fi
# ---- Watcher update, setup only, under the lifecycle lock. An existing observer keeps its receipts, so
# Enable.command reports it enabled and never copies a Watcher. Validation changes nothing; it sets wh and wwas.
wcheck(){
    [[ ${#wwant} == 64 && $wwant != *[^0-9a-f]* ]] || err 'This kit was not built correctly. Nothing was changed.'
    paths && readmark && survey && (( ${installed[(Ie)$observer]} )) && verified "$observer" &&
        folder "$gm" && plain "$watcher" && [[ -x $watcher ]] ||
        err 'The Game Mode helper differs from its install receipt. Nothing was changed. See Settings → Maintenance.'
    wh=$(digest "$watcher") && (( ${wold[(Ie)$wh]} )) ||
        err 'The installed Game Mode Watcher is not a build this kit can replace. Nothing was changed. Use Off, or Settings → Maintenance → Reset setup.'
    bundled_watcher ||
        err 'The bundled Game Mode Watcher failed its integrity or signature check. Use the original kit. Nothing was changed.'
    if loaded "$observer"; then
        ! isdisabled "$observer" || err 'The Game Mode helper is still stopping. Run Off, then choose Set Up again. Nothing was changed.'
        wwas=1
    elif (( ${paused[(Ie)$observer]} )); then
        wwas=0
    else
        err 'Game Mode is set up, but its observer is not running. Nothing was changed. Choose Settings → Maintenance → Reset setup, then Set Up.'
    fi
}
# Idle as in Stage.zsh, reported by the current launchd PID, or a verified parked monitor. Never with a pending
# direct route, or while the observer reports playback or an editing hold.
wquiet(){
    local m p f=${tmp}live-airpods-monitor.state
    ! recorded && ! here "$dir/auto-recording" || return 1
    m=$(monitor)
    if [[ $m == on ]]; then
        p=$(field "$label" pid) || return 1
        [[ $p == <-> ]] && plain "$f" &&
            /usr/bin/grep -Eq "^$p (idle, AirPods released|awaiting stereo AirPods|paused for handoff|awaiting Live)\$" "$f" &&
            /usr/bin/grep -Eq '^source=[0-9]+ output=0 keep=0 ' "$f" && ! /usr/bin/grep -q ' capture=1' "$f" || return 1
    elif [[ $m == off ]]; then
        /bin/zsh -f "$power" check >/dev/null || return 1
    else
        return 1
    fi
    if loaded "$observer"; then
        alive || return 1
        /usr/bin/awk 'NR == 1 && $3 !~ /^(Playing|Editing)/ {ok = 1} END {exit !ok}' "${tmp}live-audio-gm.state" || return 1
    fi
    return 0
}
# Saved, restore and new copies, each verified, in one owned folder on the Watcher's volume.
wprep(){
    [[ $wbk == "$gm"/Before-Watcher-* ]] && folder "$wbk" && [[ "$(vol "$wbk")" == "$(vol "$watcher")" ]] &&
    /bin/cp "$watcher" "$wbk/Watcher" && plain "$wbk/Watcher" && [[ "$(digest "$wbk/Watcher")" == "$wh" ]] &&
    /bin/cp "$wbk/Watcher" "$wbk/Watcher.restore" && plain "$wbk/Watcher.restore" && [[ -x "$wbk/Watcher.restore" ]] &&
    /usr/bin/cmp -s "$wbk/Watcher" "$wbk/Watcher.restore" && /usr/bin/codesign --verify --strict "$wbk/Watcher.restore" 2>/dev/null &&
    /bin/cp "$wnew" "$wbk/Watcher.new" && /bin/chmod 700 "$wbk/Watcher.new" && plain "$wbk/Watcher.new" &&
    [[ "$(digest "$wbk/Watcher.new")" == "$wwant" ]] && /usr/bin/codesign --verify --strict "$wbk/Watcher.new" 2>/dev/null &&
    /usr/bin/cmp -s "$watcher" "$wbk/Watcher"
}
# Start the observer and accept only a fresh report, written at or after $1, from its current launchd PID.
wstart(){
    local i
    verified "$observer" || return 1
    if ! loaded "$observer"; then /bin/launchctl bootstrap "$dom" "$agents/$observer.plist" 2>/dev/null || true; fi
    up "$observer" || return 1
    for i in {1..50}; do
        if [[ "$(field "$observer" program)" == "$watcher" ]] && alive &&
           /usr/bin/awk -v t="$1" 'NR == 1 && $2 >= t {ok = 1} END {exit !ok}' "${tmp}live-audio-gm.state"; then
            return 0
        fi
        /bin/sleep 0.2
    done
    return 1
}
# Restore the previous Watcher, only over our own new copy, and restart only a job that was running. Never returns.
wundo(){
    local problem='' t
    trap '' INT TERM HUP
    if (( wstep && wwas )); then
        if loaded "$observer"; then /bin/launchctl bootout "$dom/$observer" 2>/dev/null || true; fi
        gone "$observer" || gone "$observer" || problem='The Game Mode helper is still stopping.'
    fi
    if ! /usr/bin/cmp -s "$watcher" "$wbk/Watcher"; then
        current_watcher && plain "$wbk/Watcher.restore" && plain "$wbk/Watcher" &&
            [[ "$(digest "$wbk/Watcher.restore")" == "$wh" ]] &&
            /usr/bin/cmp -s "$wbk/Watcher.restore" "$wbk/Watcher" && /bin/mv -f "$wbk/Watcher.restore" "$watcher" &&
            /usr/bin/cmp -s "$watcher" "$wbk/Watcher" || problem+=' The installed Watcher could not be restored and was left as is.'
    fi
    if [[ -z $problem ]] && (( wstep && wwas )); then
        t=$(/bin/date +%s) && wstart "$t" || problem='The previous Watcher is back in place but did not restart.'
    fi
    if [[ -n $problem ]]; then err "$1 ${problem# } The saved copy is in $wbk. Run Set Up again, or Off." 1; fi
    err "$1 The previous Game Mode Watcher was restored. The saved copy is in $wbk" "${2:-1}"
}
if [[ $mode == native ]]; then
    if ! here "$agents"; then /bin/mkdir -m 700 "$agents"; fi
    folder "$agents" || err 'Check the login items folder.'
    /bin/zsh -f "$kit/MenuBar.zsh" check >&2 || err 'Check the menu bar login item before setup.'
    if (( ${installed[(Ie)$observer]} )); then compatible_watcher || err 'Check the existing Game Mode helper.'; fi
elif [[ $mode == setup ]]; then
    # Check Sonoma's Core Audio process list before changing a device, asking
    # for any permission, or parking an existing monitor. Native mode needs none.
    if [[ $osmajor == 14 ]]; then
        bundled_watcher || err 'Check the bundled Game Mode helper.'
        "$wnew" --live-support || err 'Core Audio cannot identify apps using the Live output. Update macOS and retry Set Up Ableton. You can still use your AirPods in Mac Sound.'
    fi
    wneed=0 wwas=0 wstep=0 wh='' wbk='' wt=''
    # Refuse an unknown, changed, linked or unowned Watcher before Stage.zsh can update or park the monitor.
    if (( ${installed[(Ie)$observer]} )) && ! compatible_watcher; then wneed=1; wcheck; fi
    /bin/zsh -f "$kit/MenuBar.zsh" check >&2 || err "Check the menu bar login item before setup."
    if (( wneed )); then
        # A running observer must update successfully or roll back before
        # Stage is allowed to park or update a running audio monitor.
        /bin/zsh -f "$power" check >/dev/null || err 'Check the monitor installation.'
        ! here "$dir/auto-recording" || err 'The direct route still needs recovery. Check Settings → Maintenance. Nothing was changed.'
        wquiet || err "$wbusy Nothing was changed."
        wbk=$(/usr/bin/mktemp -d "$gm/Before-Watcher-XXXXXXXX") || err 'Could not save the previous Watcher. Nothing was changed.'
        wprep || err "Could not prepare the Watcher update. The Game Mode helper was not changed. Copies are in $wbk"
        wquiet || err "$wbusy The Game Mode helper was not changed. Copies are in $wbk"
        trap 'wundo "Interrupted."' INT TERM HUP
        if (( wwas )); then
            wstep=1
            /bin/launchctl bootout "$dom/$observer" 2>/dev/null || true
            gone "$observer" || wundo 'The previous Game Mode helper did not stop in time.'
        fi
        wstep=2
        # Atomic rename on the same volume. The saved copy stays where it is.
        plain "$watcher" && plain "$wbk/Watcher.new" && plain "$wbk/Watcher" &&
            [[ "$(digest "$watcher")" == "$wh" && "$(digest "$wbk/Watcher.new")" == "$wwant" ]] &&
            /usr/bin/cmp -s "$watcher" "$wbk/Watcher" && /bin/mv -f "$wbk/Watcher.new" "$watcher" &&
            plain "$watcher" && [[ -x $watcher && "$(digest "$watcher")" == "$wwant" ]] &&
            /usr/bin/codesign --verify --strict "$watcher" 2>/dev/null || wundo 'Could not replace the Watcher.'
        if (( wwas )); then
            wt=$(/bin/date +%s) && wstart "$wt" || wundo 'The updated Game Mode helper did not start and report in time.'
        fi
    fi
    rc=0
    /bin/zsh -f "$kit/Stage.zsh" --park >&2 || rc=$?
    if (( rc && wneed )); then wundo 'Audio setup did not finish.' "$rc"; fi
    if (( rc == 5 )); then exit 5; fi
    if (( rc )); then err 'Setup is incomplete. Resolve the issue above and try again.' 1; fi
    trap - INT TERM HUP
    integration=live pending=0
    if [[ -n $installMode ]]; then selection=$installMode; fi
else
    if [[ $integration == live ]]; then /bin/zsh -f "$power" check >/dev/null || err 'Check the monitor installation.'; fi
    configured || err 'Finish setup in Headphone Relay to enable Game Mode and recording protection.' 4
fi
before=off
if [[ $integration == live ]]; then before=$(monitor); fi
[[ $before == on || $before == off ]] || err 'The monitor state could not be verified. Try Off first.'
abort_start(){
    trap - INT TERM HUP
    if [[ $before == off ]]; then
        if [[ -n $installMode ]]; then
            pending=1
            if /bin/zsh -f "$power" off >&2 && saveprofile "$previousMode"; then
                current
                if [[ $now == on ]]; then err 'Ableton setup did not finish. AirPods are still enabled across apps. Retry Set Up Ableton in Settings.' 1; fi
            fi
        fi
        pause_all || err 'Check the installed services and retry Off.' 1
        if [[ $mode == setup ]] && (( wneed && ! wwas )); then wundo "$1"; fi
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
if [[ $mode == native ]]; then
    /bin/zsh -f "$automation/Payload/Setup.zsh" native >&2 || abort_start 'Game Mode setup did not finish. Retry setup to continue.'
elif [[ $mode == setup ]]; then
    /bin/zsh -f "$automation/Enable.command" >&2 || abort_start 'Game Mode setup did not finish. Retry setup to continue.'
fi
survey && configured || abort_start 'Game Mode setup could not be verified.'
for i in {1..20}; do if alive; then break; fi; /bin/sleep 0.2; done
alive || abort_start 'No response from the Game Mode helper. Check Login Items and finish setup.'
if routing; then /bin/zsh -f "$power" on >&2 || abort_start 'The monitor did not start.'; fi
if [[ $mode == setup || $mode == native ]]; then saveprofile "$selection" || abort_start 'Could not save your operating mode.'; fi
writemark || abort_start 'Could not finish saving the switch state.'
current
[[ $now == on ]] || abort_start 'Could not verify the audio monitor and Game Mode together.'
trap - INT TERM HUP
if [[ $mode == setup ]]; then
    if (( wneed )); then
        # Retain exactly one original after a successful update.
        if folder "$wbk" && plain "$wbk/Watcher" && plain "$wbk/Watcher.restore" &&
           [[ "$(digest "$wbk/Watcher")" == "$wh" ]] && /usr/bin/cmp -s "$wbk/Watcher" "$wbk/Watcher.restore"; then
            /bin/unlink "$wbk/Watcher.restore" || say "The extra restore copy is in $wbk"
        fi
        say "Updated the Game Mode observer. The previous copy is saved in $wbk"
    fi
fi
if [[ $mode == setup || $mode == native ]]; then
    /bin/zsh -f "$kit/MenuBar.zsh" install >&2 || err 'Audio is on. The menu bar item could not be saved for login. Open Headphone Relay from Applications to use the switch.' 1
fi
print on
exit 0
