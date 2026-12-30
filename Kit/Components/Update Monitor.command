#!/bin/zsh -f
# Update only the per-user monitor while it is idle. Leave the existing device, launch plist and Live untouched.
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
cd "${0:A:h}"
print -r -- '@MONITOR@  Live AirPods.app/Contents/MacOS/LiveAirPods' | /usr/bin/shasum -a 256 -c - >/dev/null || exit 2
[[ $# == 0 || ( $# == 1 && $1 == --check ) ]] || exit 2
if (( $# == 0 )); then
    lock="$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)live-airpods-lifecycle.lock"
    zmodload zsh/system
    if [[ -e "$lock" || -L "$lock" ]]; then
        [[ -f "$lock" && -O "$lock" && ! -L "$lock" && "$(/usr/bin/stat -f %l "$lock")" == 1 ]] || exit 2
    else
        (set -C; : >"$lock")
    fi
    zsystem flock -t 1 "$lock" || { print 'Another change is in progress.'; exit 2; }
fi
/bin/zsh -f ./Power.command check >/dev/null
err(){ print -u2 -r -- "$*"; exit 1; }
dom=gui/$(id -u)
label=local.live-airpods-stereo
svc="$dom/$label"
dir="$HOME/Library/Application Support/Live AirPods"
agent="$HOME/Library/LaunchAgents/$label.plist"
stamp="$dir/installed-by-live-airpods"
dest="$dir/Live AirPods.app"
bin="$dest/Contents/MacOS/LiveAirPods"
file=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)live-airpods-monitor.state
incoming="$PWD/Live AirPods.app"
for filepart in "$dir" "$agent" "$stamp" "$dest" "$bin" "$incoming" "$file"; do
    [[ -e "$filepart" && -O "$filepart" && ! -L "$filepart" ]] || err 'Install an earlier version first or use Install.command for a new installation.'
done
[[ "$(/usr/bin/plutil -extract ProgramArguments.0 raw "$agent")" == "$bin" ]] || err 'Login item changed.'
/usr/bin/shasum -a 256 "$bin" "$agent" | /usr/bin/cmp -s - "$stamp" || err 'Existing app changed. Left it alone.'
/usr/bin/codesign --verify --strict --all-architectures "$dest"
/usr/bin/codesign --verify --strict --all-architectures "$incoming"
[[ "$(/usr/bin/plutil -extract CFBundleIdentifier raw "$incoming/Contents/Info.plist")" == "$label" &&
   "$(/usr/bin/plutil -extract CFBundleShortVersionString raw "$incoming/Contents/Info.plist")" == 0.3.7 ]] || err 'Missing update.'
if /usr/bin/cmp -s "$bin" "$incoming/Contents/MacOS/LiveAirPods"; then print 'Already updated.'; exit 0; fi
prior=$(/usr/bin/plutil -extract CFBundleShortVersionString raw "$dest/Contents/Info.plist")
[[ "$prior" == (0.2.[012]|0.3.0|0.3.2|0.3.3|0.3.4|0.3.5|0.3.6) ||
   ( "$prior" == 0.3.7 && "$(/usr/bin/shasum -a 256 < "$bin" | /usr/bin/awk '{ print $1 }')" == (0c9fa39a95d2422fe76c7ab00476c9cf01b6a6bef9f40d8351d44eb40ba22683|973522eb59fa17fa19ecfb8fe58102958c9981105c0efbb0c4c0ce80bcc79dca|792d52fd337449a0e293fe7c5e89b63ce60b8e291981f8233939330a6b86722c|d1a2f67e27dd7538afec664eee8381276d86b40703745b952d2f657e6a1a299d|82164c8155c407b4fc0b4f197fccfa9fc9c5a7bfb2a0876e6f3c5f1b19a50e21|d4ae2c42850e1a67d08d55cf1c8d6476953428af1f96b7fd7afb4dd84453964b|2edf4f2a1b65dc92eecda0b264c8244790a5b607dbc3afe8dfbcb1647df45cfe|cfd60b6b7ffe51a81dfaed7c70fc76ad0b4fa7ab1eabb9b0ba953f105f895832|f3c249173d133e2ce21b2f260321add5781ea6d1360a2ebba5c77787d5f00007|54e73eb3424724c8ebf8bb738ccef1bbc9cd9c7c1733fe2fc020e1aeb8726d06) ) ]] ||
    err 'This monitor build is not on the upgrade list. Nothing was changed.'
idle(){
    local first
    first=$(/usr/bin/awk 'NR==1{print $1}' "$file")
    [[ "$first" == <-> ]] &&
    /bin/launchctl print "$svc" | /usr/bin/grep -E "^[[:space:]]*pid = $first$" >/dev/null &&
    /usr/bin/grep -Eq '^[0-9]+ (idle, AirPods released|awaiting stereo AirPods|paused for handoff|awaiting Live)$' "$file" &&
    /usr/bin/grep -E '^source=[0-9]+ output=0 keep=0 ' "$file" >/dev/null &&
    ! /usr/bin/grep -q ' capture=1' "$file" &&
    [[ ! -e "$dir/auto-recording" && ! -L "$dir/auto-recording" ]]
}
idle || err 'Stop Live playback and allow effects to fade. No changes were made.'
if [[ $# == 1 && "$1" == --check ]]; then print 'Stopped and ready.'; exit 0; fi
[[ $# == 0 ]] || err 'Unsupported option.'
safe=$(/usr/bin/mktemp -d "$dir/Before-0.3.7.XXXXXXXX")
/usr/bin/ditto "$incoming" "$safe/New.app"
/usr/bin/codesign --verify --strict --all-architectures "$safe/New.app"
/bin/cp "$stamp" "$safe/receipt"
idle || err 'Playback resumed. The active monitor was left alone.'
restore(){
    trap - EXIT INT TERM HUP
    set +e
    local problem=''
    if [[ -d "$safe/Original.app" ]]; then
        if /bin/launchctl print "$svc" >/dev/null 2>&1; then
            /bin/launchctl bootout "$svc" 2>/dev/null
            for i in {1..35}; do
                /bin/launchctl print "$svc" >/dev/null 2>&1 || break
                /bin/sleep 0.1
            done
            if /bin/launchctl print "$svc" >/dev/null 2>&1; then problem='The replacement is still loaded.'; fi
        fi
        if [[ -z "$problem" && -d "$dest" ]]; then
            /bin/mv -n "$dest" "$safe/Failed.app" || problem='Could not put the replacement aside.'
        fi
        if [[ -z "$problem" ]]; then
            [[ ! -e "$dest" && ! -L "$dest" ]] && /bin/mv -n "$safe/Original.app" "$dest" &&
                /bin/cp "$safe/receipt" "$safe/restore.tmp" && /bin/mv "$safe/restore.tmp" "$stamp" ||
                problem='Could not restore the original app and receipt together.'
        fi
    fi
    if [[ -z "$problem" ]]; then
        /usr/bin/shasum -a 256 "$bin" "$agent" | /usr/bin/cmp -s - "$stamp" || problem='The saved receipt does not match.'
    fi
    if [[ -z "$problem" ]] && ! /bin/launchctl print "$svc" >/dev/null 2>&1; then
        /bin/launchctl bootstrap "$dom" "$agent" || problem='The original monitor is installed but did not restart.'
    fi
    [[ -z "$problem" ]] || err "Update interrupted. $problem Recovery folder: $safe"
    err "Update interrupted. Previous monitor restored. Recovery folder: $safe"
}
trap restore EXIT INT TERM HUP
/bin/launchctl bootout "$svc"
for i in {1..35}; do
    if ! /bin/launchctl print "$svc" >/dev/null 2>&1; then break; fi
    /bin/sleep 0.1
done
if /bin/launchctl print "$svc" >/dev/null 2>&1; then err 'Monitor did not stop in time.'; fi
/bin/mv "$dest" "$safe/Original.app"
/bin/mv "$safe/New.app" "$dest"
/usr/bin/shasum -a 256 "$bin" "$agent" >"$safe/updated"
/bin/mv "$safe/updated" "$stamp"
/bin/launchctl bootstrap "$dom" "$agent"
for i in {1..60}; do
    pid=$(/bin/launchctl print "$svc" 2>/dev/null | /usr/bin/awk '$1 == "pid" && $2 == "=" {print $3;exit}') || pid=''
    if [[ "$pid" == <-> && -f "$file" ]] && /usr/bin/grep -Eq "^$pid (idle, AirPods released|playing|awaiting stereo AirPods|paused for handoff|awaiting Live)$" "$file"; then
        trap - EXIT INT TERM HUP
        print 'Monitor 0.3.7 is running. Live, audio device choices, and project files were left alone.'
        print 'Saved the earlier monitor in' "$safe"
        exit 0
    fi
    /bin/sleep 0.2
done
err 'Monitor did not report a healthy start in time.'
