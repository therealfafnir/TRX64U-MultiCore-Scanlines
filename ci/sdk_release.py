#!/usr/bin/env python3
"""T303 D2, D3: when the pipeline publishes an SDK release - the one decision, read by the dispatcher (ci/dispatch.py: the SDK lane must run on this push) and by the
job that publishes (ci/publish_sdk.py).

A push to the branch main whose app/sdkpkg/SDK_VERSION has no release sdk-<version> in the builds repository publishes it, once. No other ref publishes an SDK
release: not integration, not a feature branch, not a tag, not a pull request, not a dispatch. The release is looked up by its tag, anonymously (the repository is public).

  ci/sdk_release.py due      prints true or false for the environment of the run (GITHUB_REF, GITHUB_EVENT_NAME, MC_BUILDS_REPO or ci/pkg.env)
"""
import json
import os
import re
import sys
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
VERSION_FILE = os.path.join(os.path.dirname(HERE), "app", "sdkpkg", "SDK_VERSION")
VERSION_OK = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+$")
PUBLISH_REF = "refs/heads/main"


def read_version(path=VERSION_FILE):
    v = open(path).read().strip()
    if not VERSION_OK.match(v):
        raise ValueError("%s: %r is no x.y.z" % (path, v[:40]))
    return v


def tag_of(version):
    return "sdk-" + version


def publishes_here(event, ref):
    """the push that may publish: the branch main of the repository's own pipeline"""
    return event == "push" and ref == PUBLISH_REF


def release_exists(repo, version, api="https://api.github.com", token=""):
    """True, False, or None when GitHub could not say (a failed lookup is no answer)"""
    hdr = {"Accept": "application/vnd.github+json", "User-Agent": "trx64-sdk-release"}
    if token:
        hdr["Authorization"] = "Bearer " + token
    try:
        with urllib.request.urlopen(urllib.request.Request("%s/repos/%s/releases/tags/%s" % (api, repo, tag_of(version)), headers=hdr), timeout=30) as r:
            return not json.load(r).get("draft", False)
    except urllib.error.HTTPError as e:
        return False if e.code == 404 else None
    except (urllib.error.URLError, OSError, ValueError):
        return None


def due(event, ref, exists):
    """Whether this push publishes sdk-<version>: a push to main, and the release is not there. exists None (the lookup failed) = publish: the job that publishes
    asks again and leaves a release that is there alone."""
    return publishes_here(event, ref) and exists is not True


def due_here(env=None, version_file=VERSION_FILE, lookup=release_exists):
    env = os.environ if env is None else env
    if not publishes_here(env.get("GITHUB_EVENT_NAME", ""), env.get("GITHUB_REF", "")):
        return False
    repo = env.get("MC_BUILDS_REPO")
    if not repo:
        for line in open(os.path.join(HERE, "pkg.env")):
            m = re.match(r"^MC_BUILDS_REPO=(\S+)", line)
            if m:
                repo = m.group(1)
    return due(env.get("GITHUB_EVENT_NAME", ""), env.get("GITHUB_REF", ""), lookup(repo, read_version(version_file), token=env.get("GH_TOKEN", "")))


if __name__ == "__main__":
    if sys.argv[1:] != ["due"]:
        raise SystemExit(__doc__)
    print("true" if due_here() else "false")
