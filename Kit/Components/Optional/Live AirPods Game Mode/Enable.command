#!/bin/zsh -f
set -eu
cd "${0:A:h}/Payload"
if [[ $# == 1 && "$1" == --check ]]; then exec /bin/zsh -f ./Setup.zsh check; fi
[[ $# == 0 ]] || { print 'Double-click this command to use it.'; exit 2; }
exec /bin/zsh -f ./Setup.zsh enable
