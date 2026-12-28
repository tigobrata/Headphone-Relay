#!/bin/zsh -f
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
cd "${0:A:h}"
[[ $EUID -ne 0 && $# == 1 && ( $1 == enable || $1 == repair || $1 == remove || $1 == check ) ]] || exit 2
label=local.live-airpods-banner-filter
domain=gui/$(id -u)
svc="$domain/$label"
support="$HOME/Library/Application Support"
dir="$support/Live AirPods Game Mode"
agent="$HOME/Library/LaunchAgents/$label.plist"
app="$dir/Live Banner Filter.app"
exe="$app/Contents/MacOS/BannerGuard"
receipt="$dir/filter-receipt"
lock=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)live-airpods-banner.lock
fail(){ print -u2 -r -- "$*"; exit 1; }
for pathpart in "$support" "$HOME/Library/LaunchAgents" "$dir" "$agent" "$app" "$app/Contents" "$app/Contents/MacOS" "$exe" "$receipt"; do
    [[ ! -L "$pathpart" ]] || fail 'Linked install path. Nothing changed.'
done
loaded(){ /bin/launchctl print "$svc" >/dev/null 2>&1; }
ready(){
    local pid
    pid=$(/bin/launchctl print "$svc" 2>/dev/null | /usr/bin/awk '$1=="pid" && $2=="=" {print $3}') || return 1
    [[ $pid == <-> && -f "$lock" && ! -L "$lock" && -O "$lock" ]] && /usr/bin/grep -Eq "^$pid( |$)" "$lock"
}
if [[ $1 == check ]]; then
    if ready; then
        if /usr/bin/cmp -s "$exe" 'Live Banner Filter.app/Contents/MacOS/BannerGuard'; then
            print 'Live Banner Filter is active. It covers Game Mode alerts for all apps while Relay is on.'
        else
            print 'An older or different filter is active. To filter Game Mode for all apps, remove the filter in Preferences and enable it again.'
        fi
    elif loaded; then print 'Waiting for Accessibility approval or restart.'; else print 'Live Banner Filter is off.'; fi
    exit 0
fi
plain(){ [[ -O "$1" && -f "$1" && ! -L "$1" && "$(/usr/bin/stat -f %l "$1")" == 1 ]]; }
matches(){
    /bin/launchctl print "$svc" 2>/dev/null | /usr/bin/awk -v expected="$exe" '$1=="program" && $2=="=" {sub(/^[^=]*= /,""); if ($0==expected)ok=1} END{exit !ok}'
}
if loaded && ! matches; then fail 'A different program uses this login name. Preserved.'; fi
valid(){
    plain "$agent" && plain "$exe" && plain "$receipt" &&
    [[ -O "$dir" && -f "$agent" && -f "$receipt" && -x "$exe" && -O "$exe" && -O "$agent" && -O "$receipt" ]] &&
    /usr/bin/shasum -a 256 "$exe" "$agent" | /usr/bin/cmp -s - "$receipt" &&
    [[ "$(/usr/bin/plutil -extract ProgramArguments.0 raw "$agent")" == "$exe" ]] &&
    /usr/bin/codesign --verify --strict "$app"
}
if [[ $1 == remove ]]; then
    if [[ ! -e "$app" && ! -e "$agent" && ! -e "$receipt" && ! -e "$dir/filter-template.plist" ]] && ! loaded; then print 'Filter is already off.'; exit 0; fi
    if ! valid; then
        # A partial commit is removable only when all remaining parts match.
        [[ -O "$dir" && -d "$dir" ]] || fail 'Unrecognized filter location.'
        expected="$dir/filter-template.plist"
        if [[ -e "$app" ]]; then
            [[ -O "$app" ]] && plain "$exe" && /usr/bin/codesign --verify --strict "$app" &&
            [[ "$(/usr/bin/shasum -a 256 <"$exe" | /usr/bin/awk '{print $1}')" == '@BANNER@' ]] || fail 'Changed filter. Preserved.'
        fi
        if [[ -e "$agent" ]]; then
            plain "$agent" && plain "$expected" && /usr/bin/cmp -s "$agent" "$expected" &&
            [[ "$(/usr/bin/plutil -extract ProgramArguments.0 raw "$agent")" == "$exe" ]] ||
              fail 'Unrecognized login item. Preserved.'
        fi
        if [[ -e "$receipt" ]]; then
            plain "$receipt" && plain "$expected" || fail 'Changed filter receipt. Preserved.'
            ( print -r -- "@BANNER@  $exe"
              print -r -- "$(/usr/bin/shasum -a 256 <"$expected" | /usr/bin/awk '{print $1}')  $agent" ) | /usr/bin/cmp -s - "$receipt" ||
              fail 'Changed filter receipt. Preserved.'
        fi
    fi
    if loaded; then
        /bin/launchctl bootout "$svc"
        for i in {1..30}; do if ! loaded; then break; fi; /bin/sleep 0.1; done
        if loaded; then fail 'The filter is still stopping. Retry removal.'; fi
    fi
    dst=$(/usr/bin/mktemp -d "$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)LiveAirPodsFilter-removed.XXXXXXXX")
    for item in "$agent" "$app" "$receipt"; do
        if [[ -e "$item" ]]; then /bin/mv -n "$item" "$dst/"; fi
    done
    item="$dir/filter-template.plist"
    if plain "$item" && [[ "$(/usr/bin/plutil -extract ProgramArguments.0 raw "$item" 2>/dev/null)" == "$exe" ]]; then /bin/mv -n "$item" "$dst/"; fi
    print 'The filter is removed. Revoke its Accessibility access in System Settings.'
    exit 0
fi
[[ -d "$dir" && -O "$dir" && -f "$dir/original" ]] || fail 'Finish setup in Headphone Relay first.'
/bin/launchctl print "$domain/local.live-airpods-game-mode" >/dev/null || fail 'The Game Mode observer is unavailable.'
print -r -- '@BANNER@  Live Banner Filter.app/Contents/MacOS/BannerGuard' | /usr/bin/shasum -a 256 -c - >/dev/null || fail 'Unexpected filter executable.'
/usr/bin/codesign --verify --strict 'Live Banner Filter.app'
# Only an explicitly approved setup action may replace a receipted older filter.
# Keep the existing filter intact on an unrecognized/partial installation.
if [[ $1 == repair && -e "$receipt" ]] && ! /usr/bin/cmp -s "$exe" 'Live Banner Filter.app/Contents/MacOS/BannerGuard'; then
    valid && [[ "$(/usr/bin/plutil -extract CFBundleIdentifier raw "$app/Contents/Info.plist")" == local.live-airpods-banner-filter ]] ||
        fail 'The installed filter differs from its receipt. Preserved.'
    /bin/zsh -f ./Filter.zsh remove >/dev/null || fail 'Could not retire the old filter. Check the existing installation.'
fi
if [[ -e "$app" || -e "$agent" || -e "$receipt" ]] || loaded; then
    valid && /usr/bin/cmp -s "$exe" 'Live Banner Filter.app/Contents/MacOS/BannerGuard' ||
      fail 'An existing filter or login item differs. Preserved.'
else
    stage=$(/usr/bin/mktemp -d "$dir/.banner.XXXXXXXX")
    /usr/bin/ditto 'Live Banner Filter.app' "$stage/Filter.app"
    /usr/bin/codesign --verify --strict "$stage/Filter.app"
    pl="$stage/agent.plist"
    /usr/bin/plutil -create xml1 "$pl"
    /usr/bin/plutil -insert Label -string "$label" "$pl"
    /usr/bin/plutil -insert ProgramArguments -array "$pl"
    /usr/bin/plutil -insert ProgramArguments.0 -string "$exe" "$pl"
    /usr/bin/plutil -insert ProgramArguments.1 -string '--login' "$pl"
    /usr/bin/plutil -insert LimitLoadToSessionType -string Aqua "$pl"
    /usr/bin/plutil -insert RunAtLoad -bool true "$pl"
    /usr/bin/plutil -insert ThrottleInterval -integer 15 "$pl"
    /usr/bin/plutil -lint "$pl" >/dev/null
    expected="$dir/filter-template.plist"
    [[ ! -e "$expected" && ! -L "$expected" ]] || fail 'Finish removing the prior filter first.'
    ( print -r -- "@BANNER@  $exe"
      print -r -- "$(/usr/bin/shasum -a 256 <"$pl" | /usr/bin/awk '{print $1}')  $agent" ) >"$stage/receipt"
    /bin/cp -n "$pl" "$expected"
    /bin/mv -n "$stage/receipt" "$receipt"
    /bin/mv -n "$stage/Filter.app" "$app"
    /bin/mv -n "$stage/agent.plist" "$agent"
    /bin/rmdir "$stage"
    valid || fail 'Filter verification failed.'
fi
if ready; then print 'Live Banner Filter is active.'; exit 0; fi
if loaded; then /bin/launchctl bootout "$svc"; fi
/bin/launchctl bootstrap "$domain" "$agent"
/bin/sleep 1
if ! ready; then
    /usr/bin/open -n -g "$app" --args --request
    print 'Allow Live Banner Filter in System Settings → Privacy & Security → Accessibility. Only this helper needs access. If the checkmark is still missing after approval, choose Set Up Banner Filter again. The helper waits for ten minutes.'
else
    print 'Live Banner Filter is active.'
fi
