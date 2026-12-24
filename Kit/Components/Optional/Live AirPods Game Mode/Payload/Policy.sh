#!/bin/sh
# The only privileged operations are the guarded writes to two Game Mode keys.
# "read" works unprivileged. Never take a path or a preference name from a caller.
set -eu
export LC_ALL=C PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 022
domain=/Library/Preferences/com.apple.gamepolicyd
file="$domain.plist"
key1=fullscreenRequirementEnabled
key2=inputFocusRequirementEnabled
fail(){ echo "$*" >&2; exit 1; }
safe(){
    [ ! -L "$file" ] || return 1
    [ ! -e "$file" ] || {
        [ -f "$file" ] && [ -r "$file" ] && [ "$(/usr/bin/stat -f %l "$file")" = 1 ] &&
        /usr/bin/plutil -lint "$file" >/dev/null
    }
}
current(){
    safe || return 1
    if [ ! -e "$file" ] || ! /usr/bin/plutil -type "$1" "$file" >/dev/null 2>&1; then
        echo x
    else
        /usr/bin/plutil -extract "$1" raw -expect bool "$file"
    fi
}
set_value(){
    old=$(current "$1") || return 1
    [ "$old" != "$2" ] || return 0
    [ "$old" = "$3" ] || return 1
    case "$2" in
      x) /usr/bin/defaults delete "$domain" "$1" || return 1 ;;
      true|false) /usr/bin/defaults write "$domain" "$1" -bool "$2" || return 1 ;;
      *) return 1 ;;
    esac
    safe && [ "$(current "$1")" = "$2" ]
}
a=$(current "$key1") && b=$(current "$key2") || fail "Can't safely read both Game Mode preferences. No changes."
if [ "$1" = read ]; then echo "$a $b"; exit 0; fi
[ "$#" = 3 ] || fail "Invalid policy arguments."
for value in "$2" "$3"; do case "$value" in true|false|x) ;; *) fail "Invalid receipt." ;; esac; done
case "$1" in
    enable)
        [ "$a $b" = "$2 $3" ] || fail "Settings changed during setup. Run Undo before trying again."
        dest1=false dest2=false ;;
    undo)
        [ "$a" = false ] || [ "$a" = "$2" ] || fail "The full-screen preference has changed externally. Left it alone."
        [ "$b" = false ] || [ "$b" = "$3" ] || fail "The focus preference has changed externally. Left it alone."
        dest1=$2 dest2=$3 ;;
    *) fail "Unknown operation." ;;
esac
[ "$a $b" != "$dest1 $dest2" ] || exit 0
newfile=no
if [ ! -e "$file" ]; then newfile=yes; fi
rollback(){
    trap - EXIT HUP INT TERM
    set_value "$key2" "$b" "$dest2" || echo "Check the input-focus preference." >&2
    set_value "$key1" "$a" "$dest1" || echo "Check the full-screen preference." >&2
    exit 1
}
trap rollback EXIT HUP INT TERM
set_value "$key1" "$dest1" "$a" || exit 1
set_value "$key2" "$dest2" "$b" || exit 1
if [ "$newfile" = yes ] && [ -f "$file" ]; then
    safe && /bin/chmod 644 "$file" || exit 1
fi
[ "$(current "$key1") $(current "$key2")" = "$dest1 $dest2" ] || exit 1
trap - EXIT HUP INT TERM
