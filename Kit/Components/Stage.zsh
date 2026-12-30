#!/bin/zsh -f
# Internal staging step. Switch.command owns the lifecycle lock and starts
# the services together, only after approval and verification.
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
[[ $# == 1 && $1 == --park ]] || err 'Use Headphone Relay setup.'
[[ $EUID != 0 && $UID == $EUID ]] || err 'Run as the signed-in user. Nothing was changed.'
[[ $HOME == /?* && $HOME != */ && $HOME != *$'\n'* && $HOME != *\\* && -d $HOME && -O $HOME ]] ||
    err 'Unsupported home folder. Nothing was changed.'
want='@MONITOR@'
version=0.3.7
kit=${0:A:h}
src="$kit/Live AirPods.app"
srcexe=$src/Contents/MacOS/LiveAirPods
power=$kit/Power.command
label=local.live-airpods-stereo
svc=gui/$UID/$label
lib=$HOME/Library
support="$lib/Application Support"
agents=$lib/LaunchAgents
dir="$support/Live AirPods"
agent=$agents/$label.plist
parked=$dir/Paused.plist
receipt=$dir/installed-by-live-airpods
app="$dir/Live AirPods.app"
exe=$app/Contents/MacOS/LiveAirPods
tmp=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)
linked='A linked or unexpected Live AirPods path needs manual review. Nothing was changed.'
unknown='Unrecognized items are in ~/Library/Application Support/Live AirPods. Nothing was changed. Move them elsewhere, then run Install again.'
here(){ [[ -e $1 || -L $1 ]]; }
folder(){ [[ -d $1 && ! -L $1 && -O $1 ]]; }
plain(){ [[ -f $1 && ! -L $1 && -O $1 && "$(/usr/bin/stat -f %l "$1")" == 1 ]]; }
loaded(){ /bin/launchctl print "$svc" >/dev/null 2>&1; }
digest(){ local h; h=$(/usr/bin/shasum -a 256 <"$1") || return 1; print -r -- "${h%% *}"; }
signed(){ /usr/bin/codesign --verify --strict --all-architectures "$1" 2>/dev/null; }
# An owned app copy whose executable is exactly the bundled build and whose signature verifies.
appok(){
    folder "$1" && folder "$1/Contents" && folder "$1/Contents/MacOS" && plain "$1/Contents/MacOS/LiveAirPods" &&
    [[ "$(digest "$1/Contents/MacOS/LiveAirPods")" == "$want" ]] && signed "$1"
}

# Kit: exact build hash, signature, version. Only this bundled binary runs --check / --create-output.
[[ ${#want} == 64 && $want != *[^0-9a-f]* ]] || err 'This kit was not built correctly. Nothing was changed.'
[[ -d $src && ! -L $src && -f $srcexe && ! -L $srcexe && -x $srcexe && -f $power && ! -L $power ]] ||
    err 'Extract the entire Live AirPods folder before running the installer. Nothing was changed.'
[[ "$(digest "$srcexe")" == "$want" &&
   "$(/usr/bin/plutil -extract CFBundleShortVersionString raw -o - "$src/Contents/Info.plist" 2>/dev/null)" == "$version" ]] &&
    signed "$src" || err 'The bundled app failed its integrity or signature check. Use the original kit. Nothing was changed.'

[[ $tmp == /*/ ]] && folder "${tmp%/}" || err 'Unsupported temporary folder. Nothing was changed.'
folder "$lib" && folder "$support" || err "$linked"
for p in "$agents" "$dir"; do if here "$p"; then folder "$p" || err "$linked"; fi; done
for p in "$agent" "$parked" "$receipt" "$app"; do [[ ! -L $p ]] || err "$linked"; done

fresh=1 haveapp=0 haveplist=0
if here "$receipt"; then
    # Existing install (receipt format 0.2.0 through 0.3.7, parked or running). Preserve older versions before replacing a parked monitor.
    /bin/zsh -f "$power" check >/dev/null || err 'The existing installation did not pass verification (see above). Nothing was changed.'
    upgrade=0
    if ! /usr/bin/cmp -s "$srcexe" "$exe"; then
        # 0.3.7 also covers later previews. Admit only the known monitors from 37.10 through 37.20.
        prior=$(/usr/bin/plutil -extract CFBundleShortVersionString raw "$app/Contents/Info.plist")
        [[ "$prior" == (0.2.[012]|0.3.0|0.3.2|0.3.3|0.3.4|0.3.5|0.3.6) ||
           ( "$prior" == 0.3.7 && "$(digest "$exe")" == (0c9fa39a95d2422fe76c7ab00476c9cf01b6a6bef9f40d8351d44eb40ba22683|973522eb59fa17fa19ecfb8fe58102958c9981105c0efbb0c4c0ce80bcc79dca|792d52fd337449a0e293fe7c5e89b63ce60b8e291981f8233939330a6b86722c|d1a2f67e27dd7538afec664eee8381276d86b40703745b952d2f657e6a1a299d|82164c8155c407b4fc0b4f197fccfa9fc9c5a7bfb2a0876e6f3c5f1b19a50e21|d4ae2c42850e1a67d08d55cf1c8d6476953428af1f96b7fd7afb4dd84453964b|2edf4f2a1b65dc92eecda0b264c8244790a5b607dbc3afe8dfbcb1647df45cfe|cfd60b6b7ffe51a81dfaed7c70fc76ad0b4fa7ab1eabb9b0ba953f105f895832|f3c249173d133e2ce21b2f260321add5781ea6d1360a2ebba5c77787d5f00007|54e73eb3424724c8ebf8bb738ccef1bbc9cd9c7c1733fe2fc020e1aeb8726d06) ) ]] ||
            err 'A different monitor build is installed. Review it before replacing it.'
        upgrade=1
    fi
    fresh=0
else
    if here "$agent"; then err 'A Live AirPods login item exists without an install receipt. Nothing was changed. This needs manual review.'; fi
    if loaded; then err 'A Live AirPods monitor is loaded without an install receipt. Log out and back in, then try again. Nothing was changed.'; fi
    # Allowed leftovers: saved Before-* folders (kept untouched), Finder metadata, the microphone flag,
    # and pieces of an interrupted commit that are byte-identical to this build.
    if here "$dir"; then
        for f in "$dir"/*(DN); do
            case ${f:t} in
            (Before-*) folder "$f" || err "$unknown" ;;
            (.DS_Store) plain "$f" || err "$unknown" ;;
            (prefer-internal-mic|lower-latency.enabled|universal.enabled) plain "$f" && [[ ! -s $f && "$(/usr/bin/stat -f %Lp "$f")" == 600 ]] || err "$unknown" ;;
            ('Live AirPods.app') appok "$f" && haveapp=1 || err "$unknown" ;;
            (Paused.plist) plain "$f" && haveplist=1 || err "$unknown" ;;
            (*) err "$unknown" ;;
            esac
        done
    fi
fi
"$srcexe" --check || err 'Install BlackHole 2ch first and leave it off the system input and output. Nothing was changed.' 5
if ! here "$agents"; then
    /bin/mkdir -m 700 "$agents" && folder "$agents" || err 'Cannot create the login items folder.'
fi

if (( ! fresh && upgrade )); then
    # Never interrupt an active, unrecognized or recording monitor.
    idle_upgrade(){
        local statefile pid
        ! here "$dir/auto-recording" || err 'Finish recording before updating the monitor.'
        if ! here "$agent"; then return 0; fi
        statefile=${tmp}live-airpods-monitor.state
        pid=$(/bin/launchctl print "$svc" | /usr/bin/awk '$1=="pid" && $2=="=" {print $3; exit}')
        [[ $pid == <-> ]] && plain "$statefile" &&
            /usr/bin/grep -Eq "^$pid (idle, AirPods released|awaiting stereo AirPods|paused for handoff|awaiting Live)$" "$statefile" &&
            /usr/bin/grep -Eq '^source=[0-9]+ output=0 keep=0 ' "$statefile" &&
            ! /usr/bin/grep -q ' capture=1' "$statefile" ||
            err 'Stop playback and recording and wait for Live to release the AirPods before updating.'
    }
    idle_upgrade
    safe=$(/usr/bin/mktemp -d "$dir/Before-0.3.7.XXXXXXXX")
    /usr/bin/ditto "$src" "$safe/New.app" && appok "$safe/New.app" || err 'Could not verify the new monitor.'
    /bin/cp "$receipt" "$safe/receipt" || err 'Could not back up the monitor receipt.'
    idle_upgrade
    /bin/zsh -f "$power" off || err 'The previous monitor did not stop safely.'
    plain "$parked" && ! here "$agent" && ! loaded || err 'Check the monitor before updating.'
    b=$(digest "$parked") && print -r -- "$want  $exe"$'
'"$b  $agent" >"$safe/new-receipt" || err 'Could not stage the monitor receipt.'
    rollback_monitor(){
        trap - EXIT INT TERM HUP
        if [[ -d "$safe/Original.app" ]]; then
            if here "$app"; then /bin/mv -n "$app" "$safe/Failed.app" || return 1; fi
            ! here "$app" && /bin/mv -n "$safe/Original.app" "$app" &&
              /bin/cp "$safe/receipt" "$safe/old" && /bin/mv "$safe/old" "$receipt"
        fi
    }
    trap rollback_monitor EXIT
    trap 'exit 1' INT TERM HUP
    /bin/mv -n "$app" "$safe/Original.app" && ! here "$app" && /bin/mv -n "$safe/New.app" "$app" &&
        appok "$app" && /bin/mv "$safe/new-receipt" "$receipt" &&
        /bin/zsh -f "$power" check >/dev/null || err 'Could not verify the replacement. Check the saved monitor.'
    trap - EXIT INT TERM HUP
fi

if (( fresh )); then
    stage=''
    cleanup(){ if [[ -n $stage && $stage == "$support"/.live-airpods-install.* && -d $stage && ! -L $stage ]]; then /bin/rm -rf -- "$stage"; fi; }
    trap cleanup EXIT
    trap 'err "Interrupted. Run Install again to finish." 1' INT TERM HUP
    stage=$(/usr/bin/mktemp -d "$support/.live-airpods-install.XXXXXXXX") || err 'Could not create a staging folder. Nothing was changed.'
    sapp="$stage/Live AirPods.app"
    pl=$stage/Paused.plist
    sr=$stage/installed-by-live-airpods
    /usr/bin/ditto "$src" "$sapp" && appok "$sapp" || err 'Could not stage a verified copy of the app. Nothing was installed.'
    /usr/bin/plutil -create xml1 "$pl" &&
    /usr/bin/plutil -insert Label -string "$label" "$pl" &&
    /usr/bin/plutil -insert ProgramArguments -array "$pl" &&
    /usr/bin/plutil -insert ProgramArguments.0 -string "$exe" "$pl" &&
    /usr/bin/plutil -insert LimitLoadToSessionType -string Aqua "$pl" &&
    /usr/bin/plutil -insert RunAtLoad -bool true "$pl" &&
    /usr/bin/plutil -insert KeepAlive -bool true "$pl" &&
    /usr/bin/plutil -insert ThrottleInterval -integer 10 "$pl" &&
    /usr/bin/plutil -insert ExitTimeOut -integer 4 "$pl" &&
    /usr/bin/plutil -lint "$pl" >/dev/null && /bin/chmod 600 "$pl" || err 'Could not create the login item. Nothing was installed.'
    # Receipt uses final paths; the plist line always names the LaunchAgents path (same format as 0.2.x).
    b=$(digest "$pl") && print -r -- "$want  $exe"$'\n'"$b  $agent" >"$sr" || err 'Could not write the install receipt. Nothing was installed.'
    if (( haveplist )); then /usr/bin/cmp -s "$pl" "$parked" || err "$unknown"; fi
    if ! here "$dir"; then
        /bin/mv "$stage" "$dir" || err 'Could not move the staged files into place. Nothing was installed.'
        if here "$dir/${stage:t}"; then
            err 'Another setup created the install folder at the same time. Review ~/Library/Application Support/Live AirPods, then run Install again.' 1
        fi
        stage=''
    else
        # Folder already holds saved versions or an interrupted commit: never overwrite (mv -n), receipt last.
        if (( ! haveapp )); then
            /bin/mv -n "$sapp" "$app" 2>/dev/null || true
            [[ ! -e $sapp ]] && appok "$app" || err 'Could not place the app. Run Install again.' 1
        fi
        if (( ! haveplist )); then
            /bin/mv -n "$pl" "$parked" 2>/dev/null || true
            [[ ! -e $pl ]] && plain "$parked" || err 'Could not place the login item. Run Install again.' 1
        fi
        /bin/mv -n "$sr" "$receipt" 2>/dev/null || true
        [[ ! -e $sr ]] && plain "$receipt" || err 'Could not write the install receipt. Run Install again.' 1
    fi
fi

trap 'err "Interrupted. Live AirPods is installed but may be off. Run Install again to finish." 1' INT TERM HUP
/bin/zsh -f "$power" check >/dev/null || err 'The installed files did not verify (see above). Run Install again; if this repeats, run Uninstall.command.' 1
"$srcexe" --create-output || err 'Live AirPods is installed but off: the Live AirPods output could not be created. Check BlackHole 2ch, then run Install again.' 1
trap - INT TERM HUP
exit 0
