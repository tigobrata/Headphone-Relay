#!/bin/zsh -f
# One setup path for the app and command line.
set -eu
[[ $# == 0 ]] || { print -ru2 'Use Headphone Relay setup.'; exit 2; }
exec /bin/zsh -f "${0:A:h}/Switch.command" setup
