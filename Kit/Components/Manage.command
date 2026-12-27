#!/bin/zsh -f
# Persistent Off/On. Usage: Manage.command off|on
# off: Power.command off (stop + park the base monitor), then the Game Mode helper Undo.command whenever any part of
#      the add-on may be present (folder, observer or banner-filter login item, or loaded job). Both always attempted.
# on:  Always use the same verified switch as the panel.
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
[[ $# == 1 && ( $1 == off || $1 == on ) ]] || err 'Usage: Manage.command off|on'
mode=$1
[[ $EUID != 0 && $UID == $EUID ]] || err 'Run as the signed-in user. Nothing was changed.'
[[ $HOME == /?* && $HOME != */ && $HOME != *$'\n'* && $HOME != *\\* && -d $HOME && -O $HOME ]] ||
    err 'Unsupported home folder. Nothing was changed.'
kit=${0:A:h}
if [[ $mode == on ]]; then exec /bin/zsh -f "$kit/Switch.command" on; fi
power=$kit/Power.command
undo="$kit/Optional/Live AirPods Game Mode/Undo.command"
dom=gui/$UID
agents=$HOME/Library/LaunchAgents
gmdir="$HOME/Library/Application Support/Headphone Relay Universal Game Mode"
gmlabels=(local.hr-universal-game-mode local.hr-universal-banner-filter)
tmp=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)
lock=${tmp}hr-universal-lifecycle.lock
here(){ [[ -e $1 || -L $1 ]]; }
plain(){ [[ -f $1 && ! -L $1 && -O $1 && "$(/usr/bin/stat -f %l "$1")" == 1 ]]; }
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
[[ -f $power && ! -L $power ]] || err 'Power.command is missing from this kit. Nothing was changed.'
[[ $tmp == /*/ && -d ${tmp%/} && ! -L ${tmp%/} && -O ${tmp%/} ]] || err 'Unsupported temporary folder. Nothing was changed.'
zmodload zsh/system || err 'File locking is unavailable. Nothing was changed.'
if here "$lock"; then plain "$lock" || err 'An unrecognized lock file is in the temporary folder. Nothing was changed.'; else : >>"$lock"; fi
zsystem flock -t 1 "$lock" 2>/dev/null || err 'Another Live AirPods task is running. Wait for it to finish, then try again. Nothing was changed.'

trap 'err "Interrupted. Run Off again to finish." 1' INT TERM HUP
needundo=0
if addon; then needundo=1; fi
rc=0
/bin/zsh -f "$power" off || rc=$?
urc=0
if (( needundo )); then
    if [[ -f $undo && ! -L $undo ]]; then
        /bin/zsh -f "$undo" || urc=1
        if (( ! urc )) && ! addongone; then urc=1; fi
    else
        urc=2
    fi
fi
trap - INT TERM HUP
if (( rc )); then print -ru2 -- 'Live AirPods monitor: not turned off (see above). Run Off again.'; fi
case $urc in
(1) print -ru2 -- 'Game Mode helper: Undo did not finish (see above). Its two preferences or banner filter may still be active. Run Off again to retry.' ;;
(2) print -ru2 -- 'Game Mode helper files were found, but its Undo.command is missing from this kit. Extract the full kit, then run Off again.' ;;
(*) if (( needundo )); then print 'Game Mode helper: undone. Its original preferences were restored.'; fi ;;
esac
if (( ! rc && ! urc )); then /bin/zsh -f "$kit/MenuBar.zsh" remove; exit 0; fi
if (( rc == 2 && ! needundo )); then exit 2; fi
exit 1
