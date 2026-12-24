#!/bin/zsh -f
# One persistent per-user On/Off switch. Usage: Switch.command on|off|check
# off:   Power.command off, then launchctl disable + bootout of the receipt-verified Game Mode observer and banner
#        filter login jobs, so they also stay inactive after login. Their files, signatures, privacy approvals and
#        the two Game Mode preferences stay as they are. Only jobs this switch changed are recorded.
# on:    Power.command on, then enable + bootstrap only the jobs recorded by off. No admin prompt, no reinstall.
# check: read-only. After preflight, prints the state.
# Every mode prints one word on stdout: on, off or unknown. Messages go to stderr.
# Exit 0 done, 1 incomplete (run again), 2 refused or unknown (nothing changed), 3 recording in progress.
# Full Restore/Uninstall stays in Manage.command and Uninstall.command.
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
say(){ print -ru2 -- "$1"; }
err(){ say "$1"; print -r -- unknown; exit "${2:-2}"; }
recording="$HOME/Library/Application Support/Live AirPods/recording-mode"
recorded(){ [[ -e $recording || -L $recording ]]; }
if recorded; then err 'Choose Finish recording in Headphone Relay first.' 3; fi
[[ $# == 1 && ( $1 == on || $1 == off || $1 == check ) ]] || err 'Usage: Switch.command on|off|check'
mode=$1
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
watcher=$gm/Watcher
session="$gm/Live Session.app"
filter="$gm/Live Banner Filter.app"
guard=$filter/Contents/MacOS/BannerGuard
# Kept outside both install folders so Install and Enable never see it as an unknown leftover.
sw="$support/Headphone Relay Switch"
mark=$sw/paused
tmp=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)
lock=${tmp}live-airpods-lifecycle.lock

here(){ [[ -e $1 || -L $1 ]]; }
folder(){ [[ -d $1 && ! -L $1 && -O $1 ]]; }
plain(){ [[ -f $1 && ! -L $1 && -O $1 && "$(/usr/bin/stat -f %l "$1")" == 1 ]]; }
plist(){ /usr/bin/plutil -extract "$1" raw -o - "$2" 2>/dev/null; }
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
    for p in "$agents" "$gm" "$sw"; do if here "$p"; then folder "$p" || return 1; fi; done
}
# Same receipts Setup.zsh (observer) and Filter.zsh (banner filter) wrote at install time.
verified(){
    local a=$agents/$1.plist
    folder "$gm" && plain "$a" && [[ "$(plist Label "$a")" == "$1" && "$(plist ProgramArguments.0 "$a")" == "$(prog "$1")" ]] || return 1
    if [[ $1 == local.live-airpods-game-mode ]]; then
        plain "$gm/Launch.plist" && plain "$gm/original" && plain "$gm/receipts" && plain "$watcher" && [[ -x $watcher ]] &&
            folder "$session" && /usr/bin/cmp -s "$gm/Launch.plist" "$a" &&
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
# Sets now=on|off|unknown. Read-only.
current(){
    local m l
    now=unknown
    paths || { say 'A linked or unexpected Live AirPods folder needs manual review.'; return 0; }
    /bin/zsh -f "$power" check >/dev/null || return 0
    readmark || { say 'The switch record is unrecognized. See Settings → Maintenance.'; return 0; }
    survey || return 0
    m=$(monitor)
    if [[ $m == on ]] && ! here "$mark"; then
        now=on
    elif [[ $m == off ]]; then
        for l in $gmlabels; do if loaded "$l"; then return 0; fi; done
        for l in $installed; do if ! isdisabled "$l"; then return 0; fi; done
        now=off
    fi
}
finish(){
    current
    print -r -- "$now"
    if [[ $now == "$mode" ]]; then exit 0; fi
    say "$1"
    exit 1
}

if [[ $mode == check ]]; then
    current
    print -r -- "$now"
    if [[ $now == unknown ]]; then exit 2; fi
    exit 0
fi

# ---- Preflight for on/off: same lock and recording exclusion as Manage; nothing changes before the trap.
[[ $tmp == /*/ ]] && folder "${tmp%/}" || err 'Unsupported temporary folder. Nothing was changed.'
zmodload zsh/system || err 'File locking is unavailable. Nothing was changed.'
if here "$lock"; then plain "$lock" || err 'An unrecognized lock file is in the temporary folder. Nothing was changed.'; else : >>"$lock"; fi
zsystem flock -t 1 "$lock" 2>/dev/null || err 'Another Live AirPods task is running. Wait for it to finish, then try again. Nothing was changed.'
if recorded; then err 'Choose Finish recording in Headphone Relay first.' 3; fi
paths || err 'A linked or unexpected Live AirPods folder needs manual review. Nothing was changed.'
readmark || err 'The switch record is unrecognized. Nothing was changed. See Settings → Maintenance.'
survey || err 'Nothing was changed.'

if [[ $mode == off ]]; then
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
    say 'Headphone Relay is off and stays off after login. Files, approvals and Game Mode preferences were left in place.'
    finish 'Off did not reach a verified off state. Run Off again.'
fi

trap 'err "Interrupted. Run On again to finish." 1' INT TERM HUP
rc=0
/bin/zsh -f "$power" on >&2 || rc=$?
if (( rc )); then err 'The monitor did not turn on (see above). Paused Game Mode jobs stay paused.' $rc; fi
left=($paused)
for l in $paused; do
    if (( ${installed[(Ie)$l]} )); then
        verified "$l" || err "The monitor is on. $l changed and was left paused. See Settings → Maintenance." 1
        /bin/launchctl enable "$dom/$l" || err "The monitor is on. Could not allow $l to start. Run On again." 1
        if ! loaded "$l"; then /bin/launchctl bootstrap "$dom" "$agents/$l.plist" 2>/dev/null || true; fi
        up "$l" || err "The monitor is on. $l did not start. Run On again." 1
    elif here "$agents/$l.plist" || loaded "$l"; then
        err "The monitor is on. $l appeared during On and was left paused. Run On again." 1
    else
        # Removed since Off (for example by Manage): only clear the leftover disable so a later Enable can start it.
        /bin/launchctl enable "$dom/$l" || err "The monitor is on. Could not clear the pause for $l. Run On again." 1
    fi
    left=(${left:#$l})
    writemark $left || err 'The monitor is on. Could not update the switch record. Run On again.' 1
done
writemark $left || err 'The monitor is on. Could not clear the switch record. Run On again.' 1
trap - INT TERM HUP
say 'Headphone Relay is on and starts at login.'
finish 'On did not reach a verified on state. Run On again.'
