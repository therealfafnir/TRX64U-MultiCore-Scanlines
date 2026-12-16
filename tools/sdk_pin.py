#!/usr/bin/env python3
"""T303 D5: the SDK by pin - sdk.pin at the repository root names the one SDK release of the builds repository that our core lanes and the host lane build
against; nothing of the SDK is in git. The same file format and checks as the example repository's tools/sdk_pin.py (T279.1 D7), without its trial override.

    python3 tools/sdk_pin.py <release> [--repository R]
                          write sdk.pin from the release (e.g. sdk-0.6.3): download the tarball, check it against the release's SHA256SUMS, unpack it and take
                          sdk_version, source_commit, base_api, abi_major, api_headers_sha256 and base_archive_sha256 from its VERSION
    python3 tools/sdk_pin.py --fetch      download the pinned tarball (or take .sdk/<tarball> when its SHA-256 is the pin's), check it and unpack it into
                                          .sdk/trx64-sdk-<version>/; its VERSION must equal the pin
    python3 tools/sdk_pin.py --stage DIR  --fetch, then put the tarball and archives.sha256 (the SHA-256 of the base archives in its lib/, the list the app lanes
                                          link against, tools/sdk_core_app.sh SDK_ARCHIVES_REF) into DIR: what ci/lane.sh reads as $CI_HANDOFF/sdk
    python3 tools/sdk_pin.py --path       print the unpacked SDK's folder (after --fetch)
    python3 tools/sdk_pin.py --built      print .sdk/BUILT.json: the SDK the last --fetch unpacked

The releases live in the repository sdk_repository (the builds repository); the download is anonymous (public assets).
"""
import hashlib
import json
import os
import shutil
import sys
import tarfile
import tempfile
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PIN = os.path.join(ROOT, "sdk.pin")
SDKDIR = os.path.join(ROOT, ".sdk")
BUILT = os.path.join(SDKDIR, "BUILT.json")
CURRENT = os.path.join(SDKDIR, "CURRENT")
DEFAULT_REPO = "Jondalar/trx64mc-builds"
KEYS = ["sdk_version", "sdk_release", "sdk_repository", "sdk_tarball", "sdk_tarball_sha256", "source_commit", "base_api", "abi_major",
        "api_headers_sha256", "base_archive_sha256"]
# VERSION's key -> the pin's
FROM_VERSION = {"sdk": "sdk_version", "commit": "source_commit", "base_api": "base_api", "abi_major": "abi_major",
                "api_headers_sha256": "api_headers_sha256", "base_archive_sha256": "base_archive_sha256"}


def die(msg):
    raise SystemExit("sdk_pin: " + msg)


def read_pin(path=None):
    path = path or PIN
    if not os.path.exists(path):
        die("no sdk.pin")
    pin = {}
    for line in open(path):
        line = line.strip()
        if line and not line.startswith("#") and "=" in line:
            k, _, v = line.partition("=")
            pin[k.strip()] = v.strip()
    missing = [k for k in KEYS if not pin.get(k)]
    if missing:
        die("sdk.pin lacks %s" % ", ".join(missing))
    return pin


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def download(repo, release, name, dest):
    url = "https://github.com/%s/releases/download/%s/%s" % (repo, release, name)
    req = urllib.request.Request(url, headers={"User-Agent": "trx64-mc-sdk-pin"})
    try:
        with urllib.request.urlopen(req, timeout=120) as r, open(dest, "wb") as f:
            shutil.copyfileobj(r, f)
    except Exception as e:  # noqa: BLE001 - every failure is the same answer: no file
        die("cannot download %s: %s" % (url, e))


def sums(path):
    res = {}
    for line in open(path):
        f = line.split()
        if len(f) == 2:
            res[f[1].lstrip("*").removeprefix("./")] = f[0]
    return res


def unpack(tgz, version, dest_parent):
    top = "trx64-sdk-%s" % version
    with tarfile.open(tgz) as t:
        names = t.getnames()
        if not names or any(not (n == top or n.startswith(top + "/")) for n in names):
            die("%s does not unpack to %s/ alone" % (os.path.basename(tgz), top))
        if any(os.path.isabs(n) or ".." in n.split("/") for n in names):
            die("%s holds an absolute or .. path" % os.path.basename(tgz))
        shutil.rmtree(os.path.join(dest_parent, top), ignore_errors=True)
        try:
            t.extractall(dest_parent, filter="data")
        except TypeError:           # Python before 3.12: the checks above are the filter
            t.extractall(dest_parent)
    return os.path.join(dest_parent, top)


def version_file(sdk):
    v = {}
    for line in open(os.path.join(sdk, "VERSION")):
        k, _, val = line.strip().partition(" ")
        v[k] = val.strip()
    return v


def tarball_name(names):
    t = [n for n in names if n.startswith("trx64-sdk-") and n.endswith(".tar.gz")]
    if len(t) != 1:
        die("the release lists %d SDK tarballs in SHA256SUMS: %s" % (len(t), ", ".join(t) or "none"))
    return t[0]


def pin_text(release, pin):
    lines = ["# The TRX64 SDK our core lanes and the host lane build against (T303 D4, D5). Written by tools/sdk_pin.py %s; not edited by hand." % release,
             "# tools/sdk_pin.py --fetch downloads the tarball, checks its SHA-256 and unpacks it into .sdk/ (not in git); the build checks",
             "# the unpacked VERSION against every value below. The run on main that publishes an SDK release opens the pull request that moves this file."]
    return "\n".join(lines + ["%s=%s" % (k, pin[k]) for k in KEYS]) + "\n"


def pin_release(release, repo, pin_path=None):
    w = tempfile.mkdtemp(prefix="sdkpin-")
    try:
        download(repo, release, "SHA256SUMS", os.path.join(w, "SHA256SUMS"))
        s = sums(os.path.join(w, "SHA256SUMS"))
        name = tarball_name(s)
        tgz = os.path.join(w, name)
        download(repo, release, name, tgz)
        got = sha256(tgz)
        if got != s[name]:
            die("%s has sha256 %s, the release's SHA256SUMS says %s" % (name, got, s[name]))
        ver = name[len("trx64-sdk-"):-len(".tar.gz")]
        v = version_file(unpack(tgz, ver, w))
        if v.get("sdk") != ver:
            die("%s's VERSION says sdk %s" % (name, v.get("sdk")))
        pin = {"sdk_release": release, "sdk_repository": repo, "sdk_tarball": name, "sdk_tarball_sha256": got}
        for vk, pk in FROM_VERSION.items():
            if not v.get(vk):
                die("%s's VERSION has no %s" % (name, vk))
            pin[pk] = v[vk]
        open(pin_path or PIN, "w").write(pin_text(release, pin))
        print("sdk.pin: %s (%s, commit %s, base API %s, ABI %s), tarball sha256 %s" % (release, name, pin["source_commit"], pin["base_api"],
                                                                                    pin["abi_major"], got))
    finally:
        shutil.rmtree(w, ignore_errors=True)


def archives_list(sdk):
    """what `cd <sdk>/lib && sha256sum ./*.a` prints: the list the app lanes compare the archives they link with"""
    lib = os.path.join(sdk, "lib")
    names = sorted(n for n in os.listdir(lib) if n.endswith(".a"))
    if not names:
        die("%s holds no base archive" % lib)
    return "".join("%s  ./%s\n" % (sha256(os.path.join(lib, n)), n) for n in names)


def write_built(pin, sdk):
    v = version_file(sdk)
    built = {"sdk_version": v["sdk"], "sdk_release": pin["sdk_release"], "sdk_repository": pin["sdk_repository"], "sdk_tarball": pin["sdk_tarball"],
             "sdk_tarball_sha256": pin["sdk_tarball_sha256"], "source_commit": v["commit"], "base_api": v["base_api"], "abi_major": v["abi_major"]}
    with open(BUILT, "w") as f:
        json.dump(built, f, indent=2, sort_keys=True)
        f.write("\n")
    open(CURRENT, "w").write(sdk + "\n")


def fetch(pin=None, sdkdir=None):
    pin = pin or read_pin()
    sdkdir = sdkdir or SDKDIR
    os.makedirs(sdkdir, exist_ok=True)
    for p in (BUILT, CURRENT):          # a failed fetch leaves no SDK that looks usable
        if os.path.exists(p):
            os.remove(p)
    tgz = os.path.join(sdkdir, pin["sdk_tarball"])
    if not (os.path.exists(tgz) and sha256(tgz) == pin["sdk_tarball_sha256"]):
        download(pin["sdk_repository"], pin["sdk_release"], pin["sdk_tarball"], tgz)
    got = sha256(tgz)
    if got != pin["sdk_tarball_sha256"]:
        die("%s has sha256 %s, sdk.pin wants %s" % (tgz, got, pin["sdk_tarball_sha256"]))
    sdk = unpack(tgz, pin["sdk_version"], sdkdir)
    v = version_file(sdk)
    for vk, pk in FROM_VERSION.items():
        if v.get(vk) != pin[pk]:
            die("%s/VERSION has %s %r, sdk.pin's %s is %r" % (sdk, vk, v.get(vk), pk, pin[pk]))
    write_built(pin, sdk)
    print("SDK %s (%s, commit %s) in %s" % (pin["sdk_version"], pin["sdk_release"], pin["source_commit"], sdk))
    return tgz, sdk


def stage(dest):
    tgz, sdk = fetch()
    os.makedirs(dest, exist_ok=True)
    shutil.copyfile(tgz, os.path.join(dest, os.path.basename(tgz)))
    open(os.path.join(dest, "archives.sha256"), "w").write(archives_list(sdk))
    print("staged %s and archives.sha256 in %s" % (os.path.basename(tgz), dest))


def main(argv):
    if argv == ["--fetch"]:
        fetch()
        return 0
    if len(argv) == 2 and argv[0] == "--stage":
        stage(argv[1])
        return 0
    if argv == ["--built"]:
        if not os.path.exists(BUILT):
            die("no SDK unpacked: run tools/sdk_pin.py --fetch")
        print(open(BUILT).read(), end="")
        return 0
    if argv == ["--path"]:
        if not (os.path.exists(BUILT) and os.path.exists(CURRENT)):
            die("no SDK unpacked: run tools/sdk_pin.py --fetch")
        if json.load(open(BUILT))["sdk_release"] != read_pin()["sdk_release"]:
            die(".sdk holds another release than sdk.pin: run tools/sdk_pin.py --fetch")
        print(open(CURRENT).read().strip())
        return 0
    if len(argv) in (1, 3) and not argv[0].startswith("-"):
        repo = DEFAULT_REPO
        if len(argv) == 3:
            if argv[1] != "--repository":
                raise SystemExit(__doc__)
            repo = argv[2]
        pin_release(argv[0], repo)
        return 0
    raise SystemExit(__doc__)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
