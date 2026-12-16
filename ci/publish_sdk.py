#!/usr/bin/env python3
"""T303 D2, D3 (T261 P2, D4): the SDK lane's package as the release sdk-<sdk_version> of the builds repository, once per version, from a push to main only: the assets
trx64-sdk-<version>.tar.gz, the lane's .u2a files under their own names and SHA256SUMS (written here). A release, not a pre-release, and never latest
(ci/publish_release.py makes every release of the builds repository so). A published release is immutable: when sdk-<version> is there, nothing is published
and the log says so (ci/sdk_release.py decides the same for the dispatcher).

  ci/publish_sdk.py --dir DIR --sha FULL-SHA [--version-file app/sdkpkg/SDK_VERSION]
    DIR is the SDK lane's artifact `sdk` (ci/lane.sh sdk package): trx64-sdk-<version>.tar.gz, *.u2a, coreapp.map, SHA256SUMS. coreapp.map and the lane's SHA256SUMS
    are not published.
    env  BUILDS_TOKEN, MC_BUILDS_REPO, MC_SRC_REPO, PUBLISH_API, CI_BRANCH, CI_REF_TYPE: as ci/publish_release.py; only a push to main publishes.
    env  GITHUB_OUTPUT: the file that gets `published=true|false` and `release=<tag>` (the job sdk-pin-prs opens the pin's pull requests on true)
"""
import argparse
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import publish_release as P  # noqa: E402
import sdk_release as R  # noqa: E402


def read_version(path):
    try:
        return R.read_version(path)
    except ValueError as e:
        raise P.PublishError(str(e))


def stage(src, version, out):
    """The files of the release in out, with their SHA256SUMS; returns {name: SHA-256} of those files and their names."""
    tar = "trx64-sdk-%s.tar.gz" % version
    if not os.path.isfile(os.path.join(src, tar)):
        raise P.PublishError("%s holds no %s (app/sdkpkg/SDK_VERSION says %s)" % (src, tar, version))
    others = [n for n in os.listdir(src) if re.match(r"^trx64-sdk-.*\.tar\.gz$", n) and n != tar]
    if others:
        raise P.PublishError("%s holds another SDK package than %s: %s" % (src, tar, sorted(others)))
    names = [tar] + sorted(n for n in os.listdir(src) if n.endswith(".u2a"))
    for n in names:
        shutil.copyfile(os.path.join(src, n), os.path.join(out, n))
    sums = {n: P.sha256_file(os.path.join(out, n)) for n in names}
    with open(os.path.join(out, "SHA256SUMS"), "w") as f:
        for n in names:
            f.write("%s  %s\n" % (sums[n], n))
    return sums, names


def report(env, published, tag):
    """published=true|false and release=<tag> for the steps and jobs after this one (the file GITHUB_OUTPUT, when there is one)"""
    path = env.get("GITHUB_OUTPUT")
    if path:
        with open(path, "a") as f:
            f.write("published=%s\nrelease=%s\n" % ("true" if published else "false", tag))


def main(argv=None, env=None, log=print):
    env = os.environ if env is None else env
    pkg = P.env_file(os.path.join(HERE, "pkg.env"))
    ap = argparse.ArgumentParser()
    ap.add_argument("--dir", required=True)
    ap.add_argument("--sha", required=True)
    ap.add_argument("--version-file", default=os.path.join(os.path.dirname(HERE), "app", "sdkpkg", "SDK_VERSION"))
    ap.add_argument("--repo", default=env.get("MC_BUILDS_REPO") or pkg["MC_BUILDS_REPO"])
    ap.add_argument("--src-repo", default=env.get("MC_SRC_REPO") or pkg["MC_SRC_REPO"])
    args = ap.parse_args(argv)
    if not re.match(r"^[0-9a-f]{40}$", args.sha):
        raise P.PublishError("commit is malformed")
    if not P.guard(args, env, branches=P.SDK_BRANCHES, tags=False):
        return 0
    version = read_version(args.version_file)
    tag = R.tag_of(version)
    out = tempfile.mkdtemp()
    try:
        api = P.Api(env.get("PUBLISH_API", "https://api.github.com"), env["BUILDS_TOKEN"])
        cur = api.call("GET", "repos/%s/releases/tags/%s" % (args.repo, tag))
        if cur and not cur.get("draft"):
            log("publish_sdk: %s is already released: nothing published" % tag)
            report(env, False, tag)
            return 0
        sums, names = stage(args.dir, version, out)
        body = ("SDK %s, made from commit `%s` of the source repository by the SDK lane of its pipeline (T303): the package, the sub-apps (.u2a) of the lane and "
                "SHA256SUMS.\n\nOne release per SDK version, published by the first push to main that carries the version (T303 D2, D3)." % (version, args.sha))
        P.publish(api, args.repo, tag, args.sha, out, log=log, body=body, prerelease=False)
        log("publish_sdk: assets %s" % ", ".join(names + ["SHA256SUMS"]))
        report(env, True, tag)
    finally:
        shutil.rmtree(out, ignore_errors=True)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except P.PublishError as e:
        print("ci/publish_sdk.py: %s" % e, file=sys.stderr)
        sys.exit(1)
