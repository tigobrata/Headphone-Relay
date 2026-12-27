#!/bin/zsh -f
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
set -eu
cd "${0:A:h}"
app="$HOME/Library/Application Support/Headphone Relay Universal/Live AirPods.app/Contents/MacOS/LiveAirPods"
service=gui/$(id -u)/local.hr-universal-stereo
if [[ ! -x "$app" ]] || ! /bin/launchctl print "$service" >/dev/null 2>&1; then
    print 'The monitor is not running. Run Install.command to enable it.'
    exit 1
fi
file=$(/usr/bin/getconf DARWIN_USER_TEMP_DIR)hr-universal-monitor.state
if [[ -f "$file" && ! -L "$file" && -O "$file" ]]; then /bin/cat "$file"; fi
/bin/zsh -f ./Power.command check >/dev/null
'Live AirPods.app/Contents/MacOS/LiveAirPods' --check
print 'An output of 0 means the monitor is not sending any sound to headphones.'
print 'Timing is a software estimate. It is not a measurement at the ear.'
