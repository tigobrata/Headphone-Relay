#!/bin/zsh -f
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
payload=${0:A:h}
cd "$payload"
die(){ print -u2 -r -- "$*"; exit 1; }
[[ $EUID -ne 0 ]] || die 'Run as the signed-in user. macOS will request approval only for the two settings.'
[[ $# == 1 && ( $1 == enable || $1 == native || $1 == undo || $1 == check ) ]] || die 'Choose Set Up in Headphone Relay, or Settings → Maintenance → Reset setup.'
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
# Sibling base-monitor check. Only used from the kit layout, never from the Recovery copy.
power=${payload:h:h:h}/Power.command
parkedText='Live AirPods installation verified. Login start: off. Monitor: stopped.'
shown(){ /bin/launchctl print "$service" >/dev/null 2>&1; }
running(){ /bin/launchctl print "$service" 2>/dev/null | /usr/bin/grep -E '^[[:space:]]*state = running$' >/dev/null; }
digest(){ /usr/bin/shasum -a 256 | /usr/bin/awk '{print $1}'; }
policyText=$(<Policy.sh)
authText=$(<auth.applescript)
[[ "$(print -r -- "$policyText" | digest)" == 'e0d7064d7373bdb90c6183b720545eaaa23c407eeeb02970b9c0d92cea8f654f' && "$(print -r -- "$authText" | digest)" == '@AUTH@' ]] ||
    die 'Setup files have changed. Reinstall Headphone Relay, then choose Set Up.'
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
    stopAddon || die 'Could not stop Game Mode. The original settings receipt is safe. Choose Settings → Maintenance → Reset setup again.'
    if [[ "$first $second" == 'false false' ]]; then
        # This account never changed either global key. A different user may
        # since have restored theirs. Leave the current Mac settings alone.
        retire || die 'Game Mode is stopped. Some inactive local files remain.'
        print 'Removed the local helper. This account did not change Game Mode preferences.'
        exit 0
    fi
    change undo || die 'Game Mode stopped, but the two preferences are not restored yet. Choose Settings → Maintenance → Reset setup again to finish.'
    retire || die 'System preferences restored. Some inactive local files remain.'
    print 'The Game Mode helper is off. Both original settings were restored. Live AirPods and Ableton were left alone.'
    exit 0
fi
# The base monitor is either loaded (as before) or verified as turned off by Headphone Relay:
# Power.command check must report exactly a parked login item and a stopped monitor.
baseReady(){
    local out
    if /bin/launchctl print "$domain/local.live-airpods-stereo" >/dev/null 2>&1; then return 0; fi
    [[ ${payload:t} == Payload && ${payload:h:t} == 'Live AirPods Game Mode' && ${payload:h:h:t} == Optional &&
       ${payload:h:h:h:t} == Components && -f "$power" && ! -L "$power" ]] || return 1
    out=$(/bin/zsh -f "$power" check </dev/null) || return 1
    [[ "$out" == "$parkedText" ]]
}
disclose(){
    print 'Select your stereo AirPods in Mac Sound.'
    print 'This allows other games across the Mac to use Game Mode without full screen or focus until Reset setup.'
    print 'Game Mode can reduce resources for background tasks. It can also display an Apple notification.'
}
[[ "$(/usr/sbin/sysctl -n hw.optional.arm64)" == 1 ]] || die 'Headphone Relay needs Apple silicon.'
osversion=$(/usr/bin/sw_vers -productVersion)
[[ $osversion == <->(|.<->|.<->.<->) && ${osversion%%.*} -ge 14 ]] || die 'macOS Sonoma 14 or later is required.'
[[ -x Watcher && -x "$app/Contents/MacOS/Session" ]] || die 'The Game Mode files in this copy of Headphone Relay are incomplete. Reinstall it, then choose Set Up.'
print -r -- '@WATCHER@  Watcher' | /usr/bin/shasum -a 256 -c - >/dev/null || die 'Unexpected Game Mode payload.'
print -r -- '@SESSION@  Live Session.app/Contents/MacOS/Session' | /usr/bin/shasum -a 256 -c - >/dev/null || die 'Unexpected Game Mode payload.'
/usr/bin/codesign --verify --strict Watcher
/usr/bin/codesign --verify --strict "$app"
if [[ $action == native ]]; then
    # The panel and the system Game Mode helper communicate without a monitor.
    # This route must never bypass verification of an existing Live installation.
    for f in "${base:h}" "$base" "${base:h}/installed-by-live-airpods" "${base:h}/Paused.plist" "$agents/local.live-airpods-stereo.plist"; do
        [[ ! -L "$f" && ( "$f" == "${base:h}" || ! -e "$f" ) ]] || die 'Check the existing Ableton setup first.'
    done
    if /bin/launchctl print "$domain/local.live-airpods-stereo" >/dev/null 2>&1; then die 'Check the running Live monitor first.'; fi
else
    [[ -x "$base/Contents/MacOS/LiveAirPods" && "$(/usr/bin/plutil -extract CFBundleShortVersionString raw "$base/Contents/Info.plist")" == (0.2.[012]|0.3.0|0.3.2|0.3.3|0.3.4|0.3.5|0.3.6|0.3.7) ]] ||
        die 'Choose Set Up in Headphone Relay first. Game Mode observes the audio monitor.'
    baseReady || die 'The Live AirPods monitor is neither running nor verified as off. Nothing was changed. Choose Set Up in Headphone Relay.'
fi
savedOnly=0
if [[ -d "$dir" && -O "$dir" && ! -e "$agent" && ! -e "$orig" ]] && ! shown; then
    savedOnly=1
    for f in "$dir"/*(DN); do
        [[ "${f:t}" == Before-* && -d "$f" && ! -L "$f" && -O "$f" ]] ||
          [[ "${f:t}" == .DS_Store && -f "$f" && ! -L "$f" && -O "$f" ]] ||
          die 'Unrecognized files are in the Live AirPods Game Mode folder. Nothing was changed. Move them aside, then choose Set Up.'
    done
fi
if [[ ( -e "$dir" && $savedOnly == 0 ) || -e "$agent" ]] || shown; then
    readReceipt
    running || die 'Game Mode is set up, but its observer is not running. Choose Settings → Maintenance → Reset setup, then Set Up.'
    now=$(prefs) || die 'Could not read the two Game Mode preferences safely. Nothing was changed.'
    if [[ "$now" == 'false false' ]]; then
        print 'Already enabled. The original settings receipt was preserved.'
        exit 0
    fi
    # Retry only when both keys safely equal the recorded originals (for example, another
    # account restored them). Anything else is a foreign change and is left alone.
    [[ "$now" == "$first $second" ]] ||
        die 'The two Game Mode preferences were changed outside setup and were left alone. Choose Settings → Maintenance → Reset setup.'
    disclose
    if [[ $action == check ]]; then
        print 'Preflight passed. Set Up will ask once to allow Game Mode again. No changes were made.'
        exit 0
    fi
    # Same guarded authorization as a first setup. The receipt is read, never rewritten.
    if ! change enable; then
        if [[ "$(prefs)" == "$now" ]]; then
            die 'Canceled or unavailable. Game Mode is not enabled and the two settings are unchanged. Choose Set Up to try again.'
        fi
        die 'Settings changed during setup and were left alone. Choose Settings → Maintenance → Reset setup.'
    fi
    readReceipt
    running || die 'The two settings allow Game Mode, but its observer stopped. Choose Settings → Maintenance → Reset setup, then Set Up.'
    print 'Game Mode is enabled again. The original settings receipt was preserved.'
    exit 0
fi
prior=$(prefs) || die 'Could not read the two Game Mode preferences safely.'
read -r first second <<<"$prior"
disclose
if [[ $action == check ]]; then
    print 'Preflight passed. No changes were made.'
    ./Watcher --mode
    ./Watcher --check
    exit 0
fi
[[ -d "$agents" && -d "$support" ]] || die 'Missing login folders. Choose Set Up in Headphone Relay first.'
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
[[ ! -e "$dir" && ! -L "$dir" ]] || die 'Another setup started. Nothing was changed. Wait for it to finish, then choose Set Up.'
/bin/mv "$stage" "$dir"
stage=''
readReceipt
if ! change enable; then
    if [[ "$(prefs)" == "$prior" ]]; then
        retire || die 'Canceled. Game Mode is not enabled and no login task was created. Choose Settings → Maintenance → Reset setup to remove the inactive files.'
        die 'Canceled or unavailable. Game Mode is not enabled, no login task was added and the two settings are unchanged. Choose Set Up to try again.'
    fi
    die 'Settings changed during setup. No login task was created. Choose Settings → Maintenance → Reset setup to review and restore.'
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
    stopAddon && change undo && retire || die 'Setup did not finish and Game Mode is not enabled. Choose Settings → Maintenance → Reset setup to finish restoring.'
    die 'Could not start the Game Mode observer. The two settings were restored. Choose Set Up to try again.'
fi
print 'Game Mode is enabled and starts at login. Choose stereo AirPods in Mac Sound.'
print 'Settings → Maintenance → Reset setup restores the original two preferences.'
