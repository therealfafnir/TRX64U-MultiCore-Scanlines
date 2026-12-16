#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# T239.4.5 D9, D11: set (or renew) the registry secrets of Alex's four core repositories in one go, with gh.
#
#   tools/registry_secrets.sh [--app-key FILE] [--ssh-key FILE] [--app-id N]
#     --app-key FILE  the private key (PEM) of the organization's GitHub App trx64-mc-publisher -> secret REGISTRY_APP_KEY
#                     (a new one: the app's settings page, "Generate a private key"; then delete the old key there)
#     --ssh-key FILE  the registry signing key (OpenSSH private key, ed25519)                 -> secret REGISTRY_SSH_KEY
#                     (a new one: ssh-keygen -t ed25519 -N '' -f FILE; its public half replaces the key of the app's table
#                     in trx64-mc/registry maintainers.toml by a pull request the team merges)
#     --app-id N      variable REGISTRY_APP_ID (default 6219890)
#
# Values go to gh on stdin, never on the command line. The script prints no secret; for a signing key it prints the public half.
set -euo pipefail

REPOS="Jondalar/TRX64U-MultiCore Jondalar/TRX64-Ultimate Jondalar/TRX64-Ultimate-Kawari Jondalar/TRX64U-MC-GameBoy"
app_key="" ssh_key="" app_id=6219890
while [ $# -gt 0 ]; do
  case "$1" in
    --app-key) app_key="$2"; shift 2 ;;
    --ssh-key) ssh_key="$2"; shift 2 ;;
    --app-id) app_id="$2"; shift 2 ;;
    *) sed -n '3,13p' "$0"; exit 2 ;;
  esac
done
[ -n "$app_key$ssh_key" ] || { sed -n '3,13p' "$0"; exit 2; }
command -v gh >/dev/null || { echo "registry_secrets: gh is not installed" >&2; exit 1; }
gh auth status >/dev/null 2>&1 || { echo "registry_secrets: gh is not logged in" >&2; exit 1; }
if [ -n "$app_key" ]; then
  grep -q -- '-----BEGIN .*PRIVATE KEY-----' "$app_key" || { echo "registry_secrets: $app_key is not a PEM private key" >&2; exit 1; }
fi
if [ -n "$ssh_key" ]; then
  pub=$(ssh-keygen -y -f "$ssh_key") || { echo "registry_secrets: $ssh_key is not an OpenSSH private key without a passphrase" >&2; exit 1; }
fi
for r in $REPOS; do
  if [ -n "$app_key" ]; then
    gh secret set REGISTRY_APP_KEY -R "$r" < "$app_key"
    gh variable set REGISTRY_APP_ID -R "$r" --body "$app_id"
  fi
  [ -z "$ssh_key" ] || gh secret set REGISTRY_SSH_KEY -R "$r" < "$ssh_key"
  echo "registry_secrets: $r done"
done
if [ -n "$ssh_key" ]; then
  echo "registry_secrets: the public half for the app's table in trx64-mc/registry maintainers.toml:"
  echo "  key = \"$pub\""
fi
