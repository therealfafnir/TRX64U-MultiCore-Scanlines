#!/usr/bin/env bash
# T239.6 D17: the images directory of tests/hostapp/ab_emu.sh for the checkout this script is run in (the golden tree, or a rebuild of the host on the SDK):
#
#   <harness checkout>/tests/hostapp/ab_emu_images.sh <branch name> <out dir>      run from inside the checkout whose images are wanted
#
# 1. tools/dev.sh riscv --branch <branch name>: the RISC-V images of the working tree on the builder (hostapp_emu.elf is the host app linked with
#    -DHOSTAPP_EMU_FLASH, ci/lib.sh link_host_app);
# 2. the VIC-20's app linked from the SDK package of that same build (tools/sdk_core_app.sh, as step 6 of a core lane, ci/lane.sh), in the build image on the
#    builder through ~/scratch/appslot.sh (three app runs at a time, never beside Vivado). The VIC-20 is a large core (cores/vc20/mono/core.toml), so the
#    stage ci/trxapps.sh links no app for it; the core round of ab_emu.walk starts it;
# 3. <out dir>: hostapp_emu.elf, hostapp.elf, hostapp.app, unzip.u2a (the File Browser's unzip, ci/trxapps.sh), vc20.app, vc20.elf, and SHA256SUMS.
set -euo pipefail
ROOT="$(git rev-parse --show-toplevel)"   # the checkout the script is run in, not the one it lives in
branch="${1:?usage: tests/hostapp/ab_emu_images.sh <branch name> <out dir>}"; out="${2:?usage: tests/hostapp/ab_emu_images.sh <branch name> <out dir>}"
host="${DEV_HOST:-builder}"
slug="$(printf '%s' "$branch" | tr '/ ' '__')"
cd "$ROOT"
tools/dev.sh riscv --branch "$branch"
tree="dev-trees/$slug"
abs="$(ssh "$host" "cd $tree && pwd")"
cat > "${TMPDIR:-/tmp}/ab_emu_vc20.$$.sh" <<EOF
#!/bin/bash
cd "$abs" || exit 1
rm -rf .dev-out/ab-vc20
docker run --rm --init --cpus=4 -e HOST_UID=\$(id -u) -e HOST_GID=\$(id -g) -v "$abs":/work -w /work u64-build-env:ci bash -c '
  trap "chown -R \$HOST_UID:\$HOST_GID /work/.dev-out" EXIT
  t=\$(ls .dev-out/trxapps/trx64-sdk-*.tar.gz | head -1)
  RV_PREFIX=riscv32-unknown-elf- bash tools/sdk_core_app.sh "\$t" vc20 .dev-out/ab-vc20'
EOF
scp -q "${TMPDIR:-/tmp}/ab_emu_vc20.$$.sh" "$host:$tree/.ab-vc20.sh"; rm -f "${TMPDIR:-/tmp}/ab_emu_vc20.$$.sh"
slot='~/scratch/appslot.sh'
if ssh "$host" "[ -x $slot ]"; then ssh "$host" "$slot bash $tree/.ab-vc20.sh"; else echo "ab_emu_images: no appslot.sh on $host: run without the slot limit" >&2; ssh "$host" "bash $tree/.ab-vc20.sh"; fi
mkdir -p "$out"
scp -q "$host:$tree/.dev-out/trxapps/hostapp_emu.elf" "$host:$tree/.dev-out/trxapps/hostapp.elf" "$host:$tree/.dev-out/trxapps/hostapp.app" "$host:$tree/.dev-out/trxapps/unzip.u2a" \
       "$host:$tree/.dev-out/ab-vc20/vc20.app" "$host:$tree/.dev-out/ab-vc20/vc20.elf" "$out/"
( cd "$out" && shasum -a 256 hostapp_emu.elf hostapp.elf hostapp.app vc20.app vc20.elf unzip.u2a > SHA256SUMS && cat SHA256SUMS )
echo "ab_emu_images: $out (branch $branch, commit $(git rev-parse --short=12 HEAD)$(git diff --quiet HEAD || echo ', with uncommitted changes'))"
