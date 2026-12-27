#!/bin/zsh -f
# Run only during explicit installation or removal. Keep the switch available
# at login even when both audio services are off. No KeepAlive, no retries.
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
fail(){ print -ru2 -- "$1"; exit 2; }
[[ $# == 1 && ( $1 == install || $1 == remove || $1 == check ) && $UID != 0 && $UID == $EUID ]] || exit 2
action=$1
[[ $HOME == /* && $HOME != */ && $HOME != *$'\n'* && -d $HOME && -O $HOME ]] || exit 2
folder=$HOME/Library/LaunchAgents
name=local.headphonerelay.universal
entry=$folder/$name.plist
bundle=${0:A:h:h:h:h:h}
system='/Applications/Headphone Relay Universal.app'
localapp="$HOME/Applications/Headphone Relay Universal.app"
here(){ [[ -e "$1" || -L "$1" ]]; }
if [[ $action == install && $bundle != "$system" && $bundle != "$localapp" ]]; then
    # A local build, a mounted image or a temporary copy is never a login path.
    exit 0
fi
if [[ $action != install ]] && ! here "$entry"; then exit 0; fi
for d in "$HOME/Library" "$folder"; do
    [[ -d "$d" && ! -L "$d" && -O "$d" ]] || fail 'Check the login items folder.'
done
if [[ $action == install ]]; then
    [[ -d "$bundle" && ! -L "$bundle" && -x "$bundle/Contents/MacOS/LiveAirPodsSetup" &&
        "$(/usr/bin/plutil -extract CFBundleIdentifier raw "$bundle/Contents/Info.plist")" == "$name" ]] &&
        /usr/bin/codesign --verify --deep --strict --all-architectures "$bundle" || fail 'Check the Headphone Relay app in Applications.'
fi
temp=$(/usr/bin/mktemp "$folder/.headphone-relay.XXXXXXXX")
trap '/bin/unlink "$temp" 2>/dev/null || true' EXIT
template(){
    /usr/bin/plutil -create xml1 "$temp" &&
    /usr/bin/plutil -insert Label -string "$name" "$temp" &&
    /usr/bin/plutil -insert ProgramArguments -array "$temp" &&
    /usr/bin/plutil -insert ProgramArguments.0 -string /usr/bin/open "$temp" &&
    /usr/bin/plutil -insert ProgramArguments.1 -string '-g' "$temp" &&
    /usr/bin/plutil -insert ProgramArguments.2 -string "$1" "$temp" &&
    /usr/bin/plutil -insert ProgramArguments.3 -string '--args' "$temp" &&
    /usr/bin/plutil -insert ProgramArguments.4 -string '--menu-bar' "$temp" &&
    /usr/bin/plutil -insert LimitLoadToSessionType -string Aqua "$temp" &&
    /usr/bin/plutil -insert RunAtLoad -bool true "$temp" &&
    /usr/bin/plutil -lint "$temp" >/dev/null
}
owned(){
    [[ -f "$entry" && ! -L "$entry" && -O "$entry" && "$(/usr/bin/stat -f %l "$entry")" == 1 ]] || return 1
    local candidate
    for candidate in "$system" "$localapp"; do
        template "$candidate" || return 1
        if /usr/bin/cmp -s "$entry" "$temp"; then return 0; fi
    done
    return 1
}
if here "$entry"; then
    owned || fail 'An unfamiliar menu bar login item was left untouched.'
    if [[ $action == remove ]]; then /bin/unlink "$entry"; exit 0; fi
    if [[ $action == check ]]; then exit 0; fi
    template "$bundle"
    /usr/bin/cmp -s "$entry" "$temp" || fail 'Headphone Relay moved. Remove its old menu bar login item before reinstalling.'
elif [[ $action == install ]]; then
    template "$bundle"
    /bin/mv -n "$temp" "$entry"
    ! here "$temp" || fail 'Another login item appeared. No files were replaced.'
fi
