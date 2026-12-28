#!/bin/zsh -f
# Live AirPods uninstaller (verified installs, parked or running). Double-click (no arguments). Safe to run again.
# All checks run before any change. Order: Game Mode helper Undo, Power off, --remove-output, move files aside.
# Saved Before-* folders and unrelated files are never touched.
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
recording="$HOME/Library/Application Support/Live AirPods/recording-mode"
if [[ -e "$recording" || -L "$recording" ]]; then
    print -ru2 -- 'Finish recording and choose Restore in Headphone Relay first.'
    exit 2
fi
err(){ print -ru2 -- "$1"; exit "${2:-2}"; }
[[ $# == 0 ]] || err 'Double-click Uninstall.command to use it. Nothing was changed.'
[[ $EUID != 0 && $UID == $EUID ]] || err 'Run as the signed-in user. Nothing was changed.'
[[ $HOME == /?* && $HOME != */ && $HOME != *$'\n'* && $HOME != *\\* && -d $HOME && -O $HOME ]] ||
    err 'Unsupported home folder. Nothing was changed.'
want='@MONITOR@'
kit=${0:A:h}
src="$kit/Live AirPods.app"
srcexe=$src/Contents/MacOS/LiveAirPods
power=$kit/Power.command
undo="$kit/Optional/Live AirPods Game Mode/Undo.command"
label=local.live-airpods-stereo
dom=gui/$UID
svc=$dom/$label
lib=$HOME/Library
support="$lib/Application Support"
agents=$lib/LaunchAgents
dir="$support/Live AirPods"
agent=$agents/$label.plist
parked=$dir/Paused.plist
receipt=$dir/installed-by-live-airpods
app="$dir/Live AirPods.app"
exe=$app/Contents/MacOS/LiveAirPods
pref=$dir/prefer-internal-mic
gmdir="$support/Live AirPods Game Mode"
gmlabels=(local.live-airpods-game-mode local.live-airpods-banner-filter)
tmp=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)
pause=${tmp}live-airpods-monitor.pause
lock=${tmp}live-airpods-lifecycle.lock
linked='A linked or unexpected Live AirPods path needs manual review. Nothing was removed.'
changed='The installed files differ from the install receipt. Nothing was removed.'
here(){ [[ -e $1 || -L $1 ]]; }
folder(){ [[ -d $1 && ! -L $1 && -O $1 ]]; }
plain(){ [[ -f $1 && ! -L $1 && -O $1 && "$(/usr/bin/stat -f %l "$1")" == 1 ]]; }
loaded(){ /bin/launchctl print "$svc" >/dev/null 2>&1; }
digest(){ local h; h=$(/usr/bin/shasum -a 256 <"$1") || return 1; print -r -- "${h%% *}"; }
# Add-on may be installed (also a partial or orphaned filter/observer): any folder, login item or loaded job.
addon(){
    local l
    if here "$gmdir"; then return 0; fi
    for l in $gmlabels; do
        if here "$agents/$l.plist" || /bin/launchctl print "$dom/$l" >/dev/null 2>&1; then return 0; fi
    done
    return 1
}
addongone(){
    local l
    for l in $gmlabels; do
        if here "$agents/$l.plist" || /bin/launchctl print "$dom/$l" >/dev/null 2>&1; then return 1; fi
    done
    return 0
}

# ---- Preflight: nothing below changes anything until the "Changes" section.
[[ ${#want} == 64 && $want != *[^0-9a-f]* ]] || err 'This kit was not built correctly. Nothing was removed.'
[[ -d $src && ! -L $src && -f $srcexe && ! -L $srcexe && -x $srcexe && -f $power && ! -L $power ]] ||
    err 'Extract the entire Live AirPods folder before running the uninstaller. Nothing was removed.'
[[ "$(digest "$srcexe")" == "$want" ]] && /usr/bin/codesign --verify --strict --all-architectures "$src" 2>/dev/null ||
    err 'The bundled app failed its integrity or signature check. Use the original kit. Nothing was removed.'

[[ $tmp == /*/ ]] && folder "${tmp%/}" || err 'Unsupported temporary folder. Nothing was removed.'
zmodload zsh/system || err 'File locking is unavailable. Nothing was removed.'
if here "$lock"; then plain "$lock" || err 'An unrecognized lock file is in the temporary folder. Nothing was removed.'; else : >>"$lock"; fi
zsystem flock -t 1 "$lock" 2>/dev/null || err 'Another Live AirPods task is running. Wait for it to finish, then try again. Nothing was removed.'

folder "$lib" && folder "$support" || err "$linked"
for p in "$agents" "$dir"; do if here "$p"; then folder "$p" || err "$linked"; fi; done
for p in "$agent" "$parked" "$receipt" "$app" "$pref"; do [[ ! -L $p ]] || err "$linked"; done

# If Off paused optional login jobs, restore only the launch overrides we
# recorded. Never enable a label with a remaining file or running process.
sw="$support/Headphone Relay Switch"
mark=$sw/paused
preference=$sw/mode
paused=()
if here "$sw"; then folder "$sw" || err "$linked"; fi
modeok(){
    local v
    plain "$preference" && [[ "$(/usr/bin/stat -f %Lp "$preference")" == 600 && "$(/usr/bin/stat -f %z "$preference")" -le 16 ]] || return 1
    v=$(<"$preference")
    [[ $v == (automatic|ableton|universal|mac-automatic|mac-universal) ]] && print -r -- "$v" | /usr/bin/cmp -s - "$preference"
}
if here "$preference"; then modeok || err 'Unexpected operating mode record. Nothing was removed.'; fi
if here "$mark"; then
    plain "$mark" && [[ "$(/usr/bin/stat -f %z "$mark")" -le 128 ]] || err "$linked"
    while IFS= read -r l || [[ -n $l ]]; do
        (( ${gmlabels[(Ie)$l]} && ! ${paused[(Ie)$l]} )) || err 'Unrecognized switch record. Nothing was removed.'
        paused+=$l
    done <"$mark"
    (( $#paused )) || err 'Unrecognized switch record. Nothing was removed.'
fi
/bin/zsh -f "$kit/MenuBar.zsh" check || err 'Check the menu bar login item before uninstalling.'
base=1 resume=0
if here "$receipt"; then
    if ! here "$agent" && ! here "$parked" && ! loaded; then
        # An earlier uninstall moved the plist (and maybe the app) aside; finish it if what is left matches the receipt.
        resume=1
        plain "$receipt" || err "$changed"
        if here "$app"; then
            folder "$app" && folder "$app/Contents" && folder "$app/Contents/MacOS" && plain "$exe" &&
                [[ "$(/usr/bin/head -n 1 "$receipt")" == "$(digest "$exe")  $exe" ]] || err "$changed"
        fi
    else
        /bin/zsh -f "$power" check >/dev/null || err 'The installation did not pass verification (see above). Nothing was removed.'
    fi
elif here "$agent" || here "$parked" || here "$app" || loaded; then
    err 'Live AirPods files exist without an install receipt. Nothing was removed. If an install was interrupted, run Install.command first.'
else
    base=0
fi
choices=()
if (( base )); then choices=("$pref" "$dir/lower-latency.enabled" "$dir/universal.enabled"); fi
choiceok(){ plain "$1" && [[ ! -s $1 && "$(/usr/bin/stat -f %Lp "$1")" == 600 ]]; }
for option in "${choices[@]}"; do
    if here "$option"; then choiceok "$option" || err 'Unexpected audio preference. Nothing was removed.'; fi
done
if here "$pause"; then
    plain "$pause" && [[ "$(/usr/bin/stat -f %z "$pause")" == 6  ]] && print -r -- pause | /usr/bin/cmp -s - "$pause" ||
        err 'An unrecognized handoff pause file is in the temporary folder. Nothing was removed.'
fi
needundo=0
if addon; then
    needundo=1
    [[ -f $undo && ! -L $undo ]] ||
        err 'The Game Mode helper may be installed, but its Undo.command is missing from this kit. Extract the full kit, then run Uninstall again. Nothing was removed.'
fi
rmout=0
# A native-only install owns no audio device or stereo login override.
if (( base )); then
    rc=0
    "$srcexe" --check-removal || rc=$?
    case $rc in
    (0) rmout=1 ;;
    (9) rmout=0 ;;
    (10) err 'The Live AirPods output is in use or is the default device. Choose another device in Live and in System Settings > Sound, then run Uninstall again. Nothing was removed.' ;;
    (*) err 'Could not check the Live AirPods output safely. Nothing was removed.' ;;
    esac
fi

# ---- Changes. Every step is safe to repeat; an interruption is finished by running Uninstall again.
trap 'err "Interrupted. Run Uninstall again to finish." 1' INT TERM HUP
if (( needundo )); then
    /bin/zsh -f "$undo" ||
        err 'The Game Mode helper was not fully undone (see above). Live AirPods itself was not changed. Run Uninstall again to retry.' 1
    addongone ||
        err 'The Game Mode helper is still loaded or has a login item. Live AirPods itself was not changed. Run its Undo.command, then Uninstall again.' 1
fi
if (( $#paused )); then
    addongone || err 'A helper still has a login item. Run Uninstall again.' 1
    for l in $paused; do
        /bin/launchctl enable "$dom/$l" || err 'Could not clear the optional helper pause. Run Uninstall again.' 1
    done
    /bin/unlink "$mark" || err 'Could not clear the switch record. Run Uninstall again.' 1
    /bin/rmdir "$sw" 2>/dev/null || true
fi
if (( base && ! resume )); then
    /bin/zsh -f "$power" off >/dev/null ||
        err 'The monitor could not be turned off (see above). No Live AirPods files were removed. Run Uninstall again.' 1
fi
if here "$agent" || loaded; then err 'The monitor is still present in LaunchAgents or loaded. No files were removed. Run Uninstall again.' 1; fi
if (( rmout )); then
    "$srcexe" --remove-output ||
        err 'The monitor is off, but the Live AirPods output could not be removed. Run Uninstall again.' 1
fi
for option in "${choices[@]}"; do
    if here "$option"; then choiceok "$option" && /bin/unlink "$option" || err 'Could not clear audio preferences. Run Uninstall again.' 1; fi
done
bk=''
if (( base )); then
    bk=$(/usr/bin/mktemp -d "${tmp}LiveAirPods-removed.XXXXXXXX") || err 'The monitor is off. Could not create a backup folder. Run Uninstall again.' 1
    # Receipt moves last, so an interrupted run is recognized and finished next time.
    for f in "$parked" "$app" "$receipt"; do
        if here "$f"; then
            /bin/mv -n "$f" "$bk/" 2>/dev/null || true
            ! here "$f" || err "The monitor is off. Could not move ${f:t} aside. Run Uninstall again." 1
        fi
    done
fi
if (( base )) && here "$pause"; then /bin/unlink "$pause" 2>/dev/null || true; fi
if (( base )); then /bin/launchctl enable "$svc" 2>/dev/null || true; fi
if here "$preference"; then
    modeok && /bin/unlink "$preference" || err 'Check the operating mode record.'
    /bin/rmdir "$sw" 2>/dev/null || true
fi
if (( base )) && here "$dir"; then /bin/rmdir "$dir" 2>/dev/null || true; fi
/bin/zsh -f "$kit/MenuBar.zsh" remove || err 'Check the menu bar login item before removing the panel.' 1
trap - INT TERM HUP

if (( base )); then print -r -- "Live AirPods has been removed. The removed app and login item were moved to $bk"
else print 'Live AirPods is already removed.'; fi
if (( needundo )); then print 'The Game Mode helper was undone first.'; fi
if (( base && ! rmout )); then print 'The audio output was left in place: BlackHole is missing or the device is not one Live AirPods created.'; fi
if here "$dir"; then print 'Saved versions and other files in ~/Library/Application Support/Live AirPods were kept.'; fi
print 'BlackHole, Live and their preferences were left alone.'
exit 0
