#!/bin/zsh -f
emulate -L zsh
set -eu
setopt pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
dir="$HOME/Library/Application Support/Headphone Relay Universal"
pref="$dir/prefer-internal-mic"
[[ $EUID -ne 0 && $# == 1 && -d "$dir" && -O "$dir" && ! -L "$dir" && ! -L "$pref" ]] || exit 2
if [[ -e "$pref" ]]; then
    [[ -f "$pref" && -O "$pref" && ! -s "$pref" && "$(/usr/bin/stat -f '%l %Lp' "$pref")" == '1 600' ]] || exit 2
fi
case "$1" in
 enable)
   if [[ ! -e "$pref" ]]; then (set -C; : >"$pref"); fi
   print 'The next matching AirPods reconnect during a Live session will prefer the built-in Mac microphone when both microphones are idle.' ;;
 disable)
   if [[ -f "$pref" ]]; then /bin/unlink "$pref"; fi
   print 'Microphone correction is off. Choose any input in System Settings > Sound.' ;;
 *) exit 2 ;;
esac
