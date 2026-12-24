#!/bin/zsh -f
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
cd "${0:A:h}"
die(){ print -u2 -r -- "$*"; exit 1; }
[[ $EUID -ne 0 ]] || die 'Run as the signed-in user. macOS will request approval only for the two settings.'
[[ $# == 1 && ( $1 == enable || $1 == undo || $1 == check ) ]] || die 'Use Enable.command or Undo.command.'
action=$1
label=local.live-airpods-game-mode
domain=gui/$(/usr/bin/id -u)
service="$domain/$label"
support="$HOME/Library/Application Support"
agents="$HOME/Library/LaunchAgents"
base="$support/Live AirPods/Live AirPods.app"
dir="$support/Live AirPods Game Mode"
agent="$agents/$label.plist"
orig="$dir/original"
stamp="$dir/receipts"
app="Live Session.app"
exe="$dir/Watcher"
bundle="$dir/$app"
launch="$dir/Launch.plist"
shown(){ /bin/launchctl print "$service" >/dev/null 2>&1; }
running(){ /bin/launchctl print "$service" 2>/dev/null | /usr/bin/grep -E '^[[:space:]]*state = running$' >/dev/null; }
digest(){ /usr/bin/shasum -a 256 | /usr/bin/awk '{print $1}'; }
policyText=$(<Policy.sh)
authText=$(<auth.applescript)
[[ "$(print -r -- "$policyText" | digest)" == 'e0d7064d7373bdb90c6183b720545eaaa23c407eeeb02970b9c0d92cea8f654f' && "$(print -r -- "$authText" | digest)" == '@AUTH@' ]] ||
    die 'Setup files have changed. Use the original kit.'
prefs(){ /bin/sh -c "$policyText" game-prefs read; }
change(){
    local before after
    before=$(prefs) || return 1
    if [[ $1 == enable ]]; then
        [[ "$before" == "$first $second" ]] || return 1
        after='false false'
    else
        after="$first $second"
    fi
    if [[ "$before" != "$after" ]]; then
        /usr/bin/osascript -e "$authText" "$policyText" "$1" "$first" "$second" || return 1
    fi
    [[ "$(prefs)" == "$after" ]]
}
for f in "$support" "$agents" "$dir" "$agent" "$orig" "$stamp" "$exe" "$bundle" "$launch"; do
    [[ ! -L "$f" ]] || die 'Linked setup path. No changes were made.'
done
readReceipt(){
    [[ -f "$launch" && -O "$launch" && "$(/usr/bin/plutil -extract Label raw "$launch")" == "$label" &&
       "$(/usr/bin/plutil -extract ProgramArguments.0 raw "$launch")" == "$exe" ]] || die 'The saved login entry is invalid.'
    [[ -d "$dir" && -O "$dir" && -f "$orig" && -O "$orig" && -f "$stamp" && -O "$stamp" ]] ||
        die 'Missing original settings receipt. Nothing was overwritten.'
    read -r first second extra <"$orig"
    [[ -z "$extra" && ( $first == x || $first == true || $first == false ) &&
                       ( $second == x || $second == true || $second == false ) ]] || die 'Invalid original settings.'
    (cd "$dir" && /usr/bin/shasum -a 256 original Launch.plist) | /usr/bin/cmp -s - "$stamp" ||
        die 'The original settings or saved login entry changed. Preserving both.'
    if [[ -e "$agent" ]]; then
        [[ -f "$agent" && -O "$agent" ]] && /usr/bin/cmp -s "$launch" "$agent" ||
            die 'A different login entry uses the same name. Nothing overwritten.'
    fi
    if shown; then
        [[ -f "$agent" ]] && /bin/launchctl print "$service" | /usr/bin/awk -v expected="$exe" '$1=="program" && $2=="=" {sub(/^[^=]*= /,""); if ($0==expected)ok=1} END{exit !ok}'  ||
            die 'The running service does not match the recorded copy.'
    fi
}
retire(){
    local dst f
    dst=$(/usr/bin/mktemp -d "$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)LiveAirPodsGame-Removed.XXXXXXXX") || return 1
    for f in "$exe" "$bundle" "$orig" "$launch" "$stamp" "$dir/Recovery"; do
        if [[ -e "$f" ]]; then /bin/mv "$f" "$dst/" || return 1; fi
    done
    /bin/rmdir "$dir" 2>/dev/null || true
}
stopAddon(){
    local quarantine
    if shown; then
        /bin/launchctl bootout "$service" || return 1
        for i in {1..30}; do if ! shown; then break; fi; /bin/sleep 0.1; done
        if shown; then return 1; fi
    fi
    if [[ -e "$agent" ]]; then
        /usr/bin/cmp -s "$launch" "$agent" || return 1
        quarantine=$(/usr/bin/mktemp -d "$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)LiveAirPodsGame-Login.XXXXXXXX") || return 1
        /bin/mv "$agent" "$quarantine/" || return 1
    fi
}
if [[ $action == undo ]]; then
    if [[ ! -e "$agent" && ! -e "$orig" && ! -e "$stamp" && ! -e "$launch" && ! -e "$exe" && ! -e "$bundle" ]] && ! shown; then
        /bin/zsh -f ./Filter.zsh remove || die 'Check the remaining banner filter.'
        print 'This user has no Live AirPods Game Mode installation. Nothing changed.'
        exit 0
    fi
    readReceipt
    /bin/zsh -f ./Filter.zsh remove || die 'Check the remaining banner filter.'
    stopAddon || die 'Could not stop the add-on. The original settings receipt is safe. Run Undo again.'
    if [[ "$first $second" == 'false false' ]]; then
        # This account never changed either global key. A different user may
        # since have restored theirs. Leave the current Mac settings alone.
        retire || die 'The add-on is stopped. Some inactive local files remain.'
        print 'Removed the local helper. This account did not change Game Mode preferences.'
        exit 0
    fi
    change undo || die 'Add-on stopped. Restoration incomplete. Keep this folder and run Undo again to finish restoring the two preferences.'
    retire || die 'System preferences restored. Some inactive local files remain.'
    print 'The Game Mode add-on is off. Both original settings were restored. Live AirPods and Ableton were left alone.'
    exit 0
fi
[[ "$(/usr/sbin/sysctl -n hw.optional.arm64)" == 1 ]] || die 'This add-on needs Apple silicon.'
osversion=$(/usr/bin/sw_vers -productVersion)
(( ${osversion%%.*} >= 15 )) || die 'macOS 15 or later is required.'
[[ -x Watcher && -x "$app/Contents/MacOS/Session" ]] || die 'Extract the complete folder first.'
print -r -- '@WATCHER@  Watcher' | /usr/bin/shasum -a 256 -c - >/dev/null || die 'Unexpected Game Mode payload.'
print -r -- '@SESSION@  Live Session.app/Contents/MacOS/Session' | /usr/bin/shasum -a 256 -c - >/dev/null || die 'Unexpected Game Mode payload.'
/usr/bin/codesign --verify --strict Watcher
/usr/bin/codesign --verify --strict "$app"
[[ -x "$base/Contents/MacOS/LiveAirPods" && "$(/usr/bin/plutil -extract CFBundleShortVersionString raw "$base/Contents/Info.plist")" == (0.2.[012]|0.3.0) ]] ||
    die 'Set up the audio monitor first. This add-on observes its playback.'
/bin/launchctl print "$domain/local.live-airpods-stereo" >/dev/null 2>&1 || die 'The Live AirPods login monitor is unavailable.'
savedOnly=0
if [[ -d "$dir" && -O "$dir" && ! -e "$agent" && ! -e "$orig" ]] && ! shown; then
    savedOnly=1
    for f in "$dir"/*(DN); do
        [[ "${f:t}" == Before-* && -d "$f" && ! -L "$f" && -O "$f" ]] ||
          [[ "${f:t}" == .DS_Store && -f "$f" && ! -L "$f" && -O "$f" ]] ||
          die 'An incomplete Game Mode installation exists. Use Remove Game Mode first.'
    done
fi
if [[ ( -e "$dir" && $savedOnly == 0 ) || -e "$agent" ]] || shown; then
    readReceipt
    if running && [[ "$(prefs)" == 'false false' ]]; then
        print 'Already enabled. The original settings receipt was preserved.'
        exit 0
    fi
    die 'An incomplete or changed installation exists. Use Undo.command before enabling again.'
fi
prior=$(prefs) || die 'Could not read the two Game Mode preferences safely.'
read -r first second <<<"$prior"
print 'Requires Live audio through the monitor and stereo AirPods as the current Mac output.'
print 'This allows other games across the Mac to use Game Mode without full screen or focus until Undo.'
print 'Game Mode can reduce resources for background tasks. It can also display an Apple notification.'
if [[ $action == check ]]; then
    print 'Preflight passed. No changes were made.'
    ./Watcher --mode
    ./Watcher --check
    exit 0
fi
[[ -d "$agents" && -d "$support" ]] || die 'Missing login folders. Check Live AirPods first.'
stage=$(/usr/bin/mktemp -d "$support/.live-airpods-stage.XXXXXXXX")
trap 'if [[ -n "$stage" && -d "$stage" ]]; then /bin/mv "$stage" "$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)" 2>/dev/null || true; fi' EXIT
/bin/mkdir -m 700 -p "$stage/Recovery/Payload"
for item in Setup.zsh auth.applescript Policy.sh Filter.zsh; do
    /bin/cp "$item" "$stage/Recovery/Payload/$item"
done
/bin/cp ../Undo.command "$stage/Recovery/Undo.command"
/bin/cp Watcher "$stage/Watcher"
/usr/bin/ditto "$app" "$stage/$app"
/usr/bin/codesign --verify --strict "$stage/Watcher"
/usr/bin/codesign --verify --strict "$stage/$app"
print -r -- "$prior" >"$stage/original"
pl="$stage/Launch.plist"
/usr/bin/plutil -create xml1 "$pl"
/usr/bin/plutil -insert Label -string "$label" "$pl"
/usr/bin/plutil -insert ProgramArguments -array "$pl"
/usr/bin/plutil -insert ProgramArguments.0 -string "$exe" "$pl"
/usr/bin/plutil -insert ProgramArguments.1 -string "$bundle" "$pl"
/usr/bin/plutil -insert LimitLoadToSessionType -string Aqua "$pl"
/usr/bin/plutil -insert RunAtLoad -bool true "$pl"
/usr/bin/plutil -insert KeepAlive -bool true "$pl"
/usr/bin/plutil -insert ThrottleInterval -integer 10 "$pl"
/usr/bin/plutil -insert ExitTimeOut -integer 4 "$pl"
/usr/bin/plutil -lint "$pl" >/dev/null
(cd "$stage" && /usr/bin/shasum -a 256 original Launch.plist >receipts)
if (( savedOnly )); then
    saved=$(/usr/bin/mktemp -d "$support/Headphone Relay Saved Versions.XXXXXXXX")
    /bin/mv -n "$dir" "$saved/Game Mode" || die 'Could not preserve saved versions.'
    print -r -- "Kept the earlier backups in $saved."
fi
[[ ! -e "$dir" && ! -L "$dir" ]] || die 'Another setup started. Please check the installation.'
/bin/mv "$stage" "$dir"
stage=''
readReceipt
if ! change enable; then
    if [[ "$(prefs)" == "$prior" ]]; then
        retire || die 'Canceled. No login task was created. Run Undo to remove the inactive files.'
        die 'Canceled or unavailable. No login task was added and the two settings are unchanged.'
    fi
    die 'Settings changed during setup. No login task was created. Run Undo.command to review and restore.'
fi
startAddon(){
    [[ ! -e "$agent" && ! -L "$agent" ]] || return 1
    /bin/cp -n "$launch" "$agent" || return 1
    /usr/bin/cmp -s "$launch" "$agent" || return 1
    /bin/launchctl bootstrap "$domain" "$agent" || return 1
    /bin/sleep 1
    running
}
if ! startAddon; then
    readReceipt
    stopAddon && change undo && retire || die 'Setup did not finish. Run Undo.command to finish restoration.'
    die 'Could not start the observer. The two settings have been restored.'
fi
print 'Enabled at login. Play in Live with stereo AirPods selected. Open Check Latency.command to verify.'
print 'Keep the folder for Undo.command. It restores the original two preferences.'
