#!/usr/bin/env python3
"""T303 D5, D7: the pull requests that move the SDK pin after the run on main published a release (job sdk-pin-prs of .github/workflows/matrix.yml).

  ci/sdk_pin_prs.py --release sdk-<version> --sha FULL-SHA [--checkout DIR] [--only self|example]
    self     a pull request into integration of this repository whose only change is sdk.pin, written by tools/sdk_pin.py <release> (branch sdk-pin/<release>)
    example  a pull request into main of trx64-mc/core-example that moves its sdk.pin (its own tools/sdk_pin.py) together with the sync from this commit
             (its tools/sync_from_multicore.py <sha> --multicore <checkout>; docs/upstream/upkeep.md there) (branch sync/<release>)
    --checkout is this repository's checkout of the commit (default: the one this file sits in).

The credentials (T303 D9, Alex 2026-12-14: "App auch auf core-example"):
    example  an installation token of the organization's GitHub App trx64-mc-publisher (REGISTRY_APP_ID, REGISTRY_APP_KEY) for trx64-mc/core-example alone, contents and
             pull-requests write, minted as the registry's tools/publish_entry.py does (app_jwt, app_token). A pull request opened by an App starts the example's pipeline.
    self     the run's own GITHUB_TOKEN (the repository setting "Allow GitHub Actions to create and approve pull requests" is on, 2026-12-14; the job has contents, pull-requests and
             actions write). A pull request made with it starts no run, so the pipeline is started on the branch by workflow_dispatch (no inputs, their defaults): that run
             builds our cores and the host app against the new pin.
A target without a credential is skipped with a warning (and a line in the run's summary); a pull request GitHub refuses is an error: the release is published either way, the pull
request is opened by hand (tools/sdk_pin.py <release>).
A pull request that already exists for the branch is left alone. Exit 1 only when a target that had a credential failed.
"""
import argparse
import base64
import json
import os
import re
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SELF = "Jondalar/TRX64U-MultiCore"
EXAMPLE = "trx64-mc/core-example"
RELEASE_OK = re.compile(r"^sdk-[0-9]+\.[0-9]+\.[0-9]+(-[0-9a-f]{8})?$")
API = "https://api.github.com"


class PrError(Exception):
    pass


def b64u(b):
    return base64.urlsafe_b64encode(b).rstrip(b"=").decode()


def app_jwt(app_id, pem, now=None):
    """The App's JWT (RS256, 9 minutes) signed by openssl; the key goes through a 0600 file in a temporary directory, never argv (as the registry's tools/publish_entry.py)."""
    now = int(time.time() if now is None else now)
    head = b64u(json.dumps({"alg": "RS256", "typ": "JWT"}, separators=(",", ":")).encode())
    body = b64u(json.dumps({"iat": now - 60, "exp": now + 540, "iss": str(app_id)}, separators=(",", ":")).encode())
    with tempfile.TemporaryDirectory() as td:
        k = os.path.join(td, "key.pem")
        fd = os.open(k, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, "wb") as f:
            f.write(pem.encode() + (b"" if pem.endswith("\n") else b"\n"))
        try:
            r = subprocess.run(["openssl", "dgst", "-sha256", "-sign", k], input=(head + "." + body).encode(), capture_output=True)
        except FileNotFoundError:
            raise PrError("openssl is not installed in this environment: no App token")
    if r.returncode:
        raise PrError("openssl could not sign with the App's key: %s" % r.stderr.decode(errors="replace").strip()[:200])
    return head + "." + body + "." + b64u(r.stdout)


def call(method, url, token, body=None):
    hdr = {"Accept": "application/vnd.github+json", "Authorization": "Bearer " + token, "User-Agent": "trx64-sdk-pin-prs"}
    data = json.dumps(body).encode() if body is not None else None
    if data is not None:
        hdr["Content-Type"] = "application/json"
    try:
        with urllib.request.urlopen(urllib.request.Request(url, data=data, headers=hdr, method=method), timeout=60) as r:
            raw = r.read()
            return json.loads(raw) if raw else {}
    except urllib.error.HTTPError as e:
        raise PrError("%s %s: HTTP %d %s" % (method, url, e.code, e.read()[:300].decode("utf-8", "replace")))
    except (urllib.error.URLError, OSError) as e:
        raise PrError("%s %s: %s" % (method, url, e))


def app_token(app_id, pem, repo, api=API):
    """An installation token of the App for repo alone (contents and pull requests write); PrError when the App is not installed there."""
    jwt = app_jwt(app_id, pem)
    inst = call("GET", "%s/repos/%s/installation" % (api, repo), jwt)
    tok = call("POST", "%s/app/installations/%d/access_tokens" % (api, inst["id"]), jwt,
               {"repositories": [repo.split("/")[1]], "permissions": {"contents": "write", "pull_requests": "write"}})
    if not tok.get("token"):
        raise PrError("the App's installation %d gave no token for %s" % (inst["id"], repo))
    return tok["token"]


def credential(target, env, mint=app_token):
    """(token, where it came from) for the target, or (None, why not)"""
    if target == "self":
        t = env.get("GITHUB_TOKEN", "")
        return (t, "the run's GITHUB_TOKEN") if t else (None, "no run token")
    if env.get("REGISTRY_APP_ID") and env.get("REGISTRY_APP_KEY"):
        try:
            return mint(env["REGISTRY_APP_ID"], env["REGISTRY_APP_KEY"], EXAMPLE), "the App trx64-mc-publisher (REGISTRY_APP_ID, REGISTRY_APP_KEY)"
        except (PrError, KeyError, OSError) as e:
            return None, "the App has no installation token for %s: %s" % (EXAMPLE, e)
    return None, "no REGISTRY_APP_ID and REGISTRY_APP_KEY"


def branch_of(target, release):
    return ("sdk-pin/" if target == "self" else "sync/") + release


def pr_text(target, release, sha):
    if target == "self":
        return ("sdk.pin: %s" % release,
                "The run of the push to main (%s) published the SDK release `%s` (T303 D2, D3). This moves `sdk.pin` to it, written by `tools/sdk_pin.py %s` and nothing else (D5): "
                "the run of this pull request builds our core apps and the host app against the new release." % (sha[:8], release, release))
    return ("Sync from TRX64U-MultiCore %s, sdk.pin %s" % (sha[:8], release),
            "The run of the push to main of TRX64U-MultiCore (commit `%s`) published the SDK release `%s` (T303 D7). `tools/sync_from_multicore.py %s` and "
            "`tools/sdk_pin.py %s` in one commit (T279.1 D19); this repository's pipeline tests it, the maintainer merges." % (sha, release, sha, release))


def git(*a, cwd, token=None):
    env = None
    if token:       # the header goes through git's environment config, not argv (argv is visible to every process on the runner)
        env = dict(os.environ, GIT_CONFIG_COUNT="1", GIT_CONFIG_KEY_0="http.https://github.com/.extraheader",
                   GIT_CONFIG_VALUE_0="AUTHORIZATION: basic " + base64.b64encode(("x-access-token:" + token).encode()).decode())
    r = subprocess.run(["git"] + list(a), cwd=cwd, capture_output=True, text=True, env=env)
    if r.returncode:
        raise PrError("git %s: %s" % (a[0], r.stderr.strip()[-300:]))
    return r.stdout


def run(*a, cwd):
    r = subprocess.run(list(a), cwd=cwd, capture_output=True, text=True)
    if r.returncode:
        raise PrError("%s: %s" % (" ".join(a), (r.stderr or r.stdout).strip()[-300:]))
    return r.stdout


def retry(fn, tries=4, wait=10):
    for i in range(tries):
        try:
            return fn()
        except PrError:
            if i == tries - 1:
                raise
            time.sleep(wait)


def open_pr(repo, token, head, base, title, body, api=API):
    """the pull request, or None when one for this branch is open already"""
    owner = repo.split("/")[0]
    have = call("GET", "%s/repos/%s/pulls?state=open&head=%s:%s" % (api, repo, owner, head), token)
    if have:
        return None
    return call("POST", "%s/repos/%s/pulls" % (api, repo), token, {"title": title, "head": head, "base": base, "body": body})


def dispatch_pipeline(repo, token, branch, api=API):
    """A pull request made with GITHUB_TOKEN starts no run; a workflow_dispatch made with it does. pipeline.yml's one input (extra) has a default: none are passed."""
    call("POST", "%s/repos/%s/actions/workflows/pipeline.yml/dispatches" % (api, repo), token, {"ref": branch})


def make_branch(target, release, sha, token, checkout, url, api=API):
    repo, base = (SELF, "integration") if target == "self" else (EXAMPLE, "main")
    branch = branch_of(target, release)
    work = tempfile.mkdtemp(prefix="sdkpin-pr-")
    git("clone", "--quiet", "--branch", base, "--depth", "50", url, work, cwd=tempfile.gettempdir(), token=token)
    git("checkout", "-q", "-b", branch, cwd=work)
    if target == "self":
        retry(lambda: run(sys.executable, "-I", "tools/sdk_pin.py", release, cwd=work))
        changed = [l[3:] for l in git("status", "--porcelain", cwd=work).splitlines()]
        if changed not in ([], ["sdk.pin"]):
            raise PrError("the pin moved more than sdk.pin: %s" % changed)
    else:
        run(sys.executable, "-I", "tools/sync_from_multicore.py", sha, "--multicore", checkout, cwd=work)
        retry(lambda: run(sys.executable, "-I", "tools/sdk_pin.py", release, cwd=work))
    if not git("status", "--porcelain", cwd=work).strip():
        return work, None
    title, body = pr_text(target, release, sha)
    git("add", "-A", cwd=work)
    git("-c", "user.name=trx64-pipeline", "-c", "user.email=trx64-pipeline@users.noreply.github.com", "commit", "-q", "-m", title + "\n\n" + body, cwd=work)
    git("push", "-q", "origin", branch, cwd=work, token=token)
    return work, (repo, base, branch, title, body)


def main(argv=None, env=None, urls=None, mint=app_token, api=API):
    env = os.environ if env is None else env
    ap = argparse.ArgumentParser()
    ap.add_argument("--release", required=True)
    ap.add_argument("--sha", required=True)
    ap.add_argument("--checkout", default=ROOT)
    ap.add_argument("--only", choices=("self", "example"))
    args = ap.parse_args(argv)
    if not RELEASE_OK.match(args.release) or not re.match(r"^[0-9a-f]{40}$", args.sha):
        raise PrError("release or commit is malformed")
    red = False
    for target in ([args.only] if args.only else ["self", "example"]):
        repo = SELF if target == "self" else EXAMPLE
        token, why = credential(target, env, mint)
        if not token:
            print("::warning::sdk pin pull request for %s skipped: %s. The release %s is published; open that pull request by hand (tools/sdk_pin.py %s)." % (
                repo, why, args.release, args.release))
            print("skipped %s: %s" % (target, why))
            continue
        url = (urls or {}).get(target) or "https://github.com/%s.git" % repo
        try:
            _, pr = make_branch(target, args.release, args.sha, token, args.checkout, url, api)
            if pr is None:
                print("%s: nothing to move, the pin is already %s" % (target, args.release))
                continue
            try:
                made = open_pr(pr[0], token, pr[2], pr[1], pr[3], pr[4], api)
            except PrError as e:
                # the repository setting "Allow GitHub Actions to create and approve pull requests" is off: the branch is pushed, its run starts, the pull
                # request is opened by hand from the compare link (the release stays published; the run stays green)
                if target != "self" or "not permitted to create" not in str(e):
                    raise
                dispatch_pipeline(pr[0], token, pr[2], api)
                print("::warning::sdk pin pull request for %s not opened: Actions may not create pull requests in this repository. The branch %s is pushed and its "
                      "pipeline started; open the pull request by hand: https://github.com/%s/compare/%s...%s" % (repo, pr[2], repo, pr[1], pr[2]))
                continue
            if made and target == "self":
                dispatch_pipeline(pr[0], token, pr[2], api)
                print("self: the pipeline is started on %s (workflow_dispatch)" % pr[2])
            print("%s: %s (credential: %s)" % (target, ("pull request " + made["html_url"]) if made else "a pull request for %s is open already" % pr[2], why))
        except PrError as e:
            print("::error::sdk pin pull request for %s failed: %s" % (repo, e))
            red = True
    return 1 if red else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except PrError as e:
        print("ci/sdk_pin_prs.py: %s" % e, file=sys.stderr)
        sys.exit(1)
