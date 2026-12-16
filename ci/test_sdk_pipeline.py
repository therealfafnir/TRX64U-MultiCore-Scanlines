#!/usr/bin/env python3
"""T303 (S1-S5, the decisions that need no GitHub): unit and happy path, no network.
S1/S2 the publish decision (ci/sdk_release.py): a push to main whose SDK version has no release publishes, once; a release that is there, any other branch, a tag, a pull
      request publish nothing; a failed lookup on main publishes (the job asks again); the dispatcher starts the SDK lane for such a push whatever the plan says.
S2/S3 the lane rule (ci/dispatch.py): the SDK lane runs when the plan's apps.sdk is set (the SDK's inputs changed) or the host lane runs (T239.6 D20: the host app links
      this run's SDK package; its tests then only when its inputs changed: sdk_tests), not for a core-only change.
S3    tools/sdk_pin.py: the pin file, the fetch with its SHA-256 and VERSION checks, the staged archives list.
S4/S5 ci/sdk_pin_prs.py: the credential of each target, a target without one is skipped with a warning, and the branch it makes (the pin file the only change of the
      pull request into integration) on local repositories.

  python3 -I ci/test_sdk_pipeline.py
"""
import contextlib
import hashlib
import io
import json
import os
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "tools"))
import dispatch as D  # noqa: E402
import sdk_pin_prs as PR  # noqa: E402
import sdk_release as SR  # noqa: E402
import sdk_pin as SP  # noqa: E402

MAIN = {"GITHUB_EVENT_NAME": "push", "GITHUB_REF": "refs/heads/main"}


class Publish(unittest.TestCase):
    def test_due(self):
        self.assertTrue(SR.due("push", "refs/heads/main", False))
        self.assertTrue(SR.due("push", "refs/heads/main", None))          # GitHub could not say: the job that publishes asks again
        self.assertFalse(SR.due("push", "refs/heads/main", True))         # the next push to main with the same version publishes nothing
        for event, ref in (("push", "refs/heads/integration"), ("push", "refs/heads/t303-sdk-pipeline"), ("push", "refs/tags/v0.3.3"),
                           ("pull_request", "refs/heads/main"), ("workflow_dispatch", "refs/heads/main")):
            self.assertFalse(SR.due(event, ref, False), (event, ref))
        print("PASS T303 S1, S2: main without a release publishes; a release there, integration, a feature branch, a tag, a pull request and a dispatch do not")

    def test_due_here(self):
        with tempfile.NamedTemporaryFile("w", suffix="SDK_VERSION") as vf:
            vf.write("0.6.4\n")
            vf.flush()
            seen = []
            look = lambda repo, v, token="": seen.append((repo, v)) or False   # noqa: E731
            self.assertTrue(SR.due_here(dict(MAIN, MC_BUILDS_REPO="o/b"), vf.name, look))
            self.assertEqual(seen, [("o/b", "0.6.4")])
            seen.clear()
            self.assertFalse(SR.due_here({"GITHUB_EVENT_NAME": "push", "GITHUB_REF": "refs/heads/integration"}, vf.name, look))
            self.assertEqual(seen, [], "another ref asks GitHub nothing")
            self.assertFalse(SR.due_here(dict(MAIN), vf.name, lambda *a, **k: True))
        self.assertEqual(SR.tag_of("0.6.4"), "sdk-0.6.4")
        self.assertRegex(SR.read_version(), r"^[0-9]+\.[0-9]+\.[0-9]+$")


def dispatch(apps, env=None, lookup=lambda *a, **k: True, **plan_over):
    """ci/dispatch.py main over a feature-branch plan with these apps, as a run of env: its key=value lines"""
    plan = {"version": 1, "branch": "t303", "scope": "branch", "fundamental": False, "changed": 1, "docs_only": False, "host": False, "aux": False,
            "tests": False, "all": False, "dfx": [], "large": [], "sims": [], "apps": apps, "lanes": {"host": False, "dfx": [], "large": []},
            "base": {"commit": "a" * 40, "source": "test"}}
    plan.update(plan_over)
    with tempfile.TemporaryDirectory() as td:
        p = os.path.join(td, "plan.json")
        json.dump(plan, open(p, "w"))
        keep = {k: os.environ.pop(k) for k in ("CI_BASE_COR", "CI_BRANCH", "GITHUB_STEP_SUMMARY", "GITHUB_REF", "GITHUB_EVENT_NAME") if k in os.environ}
        os.environ.update(dict(env or {}, CI_TESTS="false"))
        out = io.StringIO()
        try:
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(io.StringIO()):
                rc = D.main([p, "--tier", "0"], get=lambda p: None, dl=None, sdk_lookup=lookup)
        finally:
            for k in list(env or {}) + ["CI_TESTS"]:
                os.environ.pop(k, None)
            os.environ.update(keep)
    assert rc == 0
    return dict(l.split("=", 1) for l in out.getvalue().splitlines() if "=" in l)


class Lanes(unittest.TestCase):
    def test_sdk_lane_by_inputs(self):
        kv = dispatch({"host": True, "core": False, "ultimate": False, "sdk": False})
        self.assertEqual((kv["sdk"], kv["sdk_tests"], kv["host"], kv["sdk_release"]), ("true", "false", "true", "false"))   # T239.6 D20: built for the host's link, not tested
        kv = dispatch({"host": False, "core": True, "ultimate": False, "sdk": False})
        self.assertEqual(kv["sdk"], "false")                                                         # the core app alone is not the SDK's input here
        kv = dispatch({"host": False, "core": True, "ultimate": False, "sdk": True})
        self.assertEqual((kv["sdk"], kv["sdk_tests"], kv["sdk_release"]), ("true", "true", "false"))   # the SDK changed: the lane runs and tests, unpublished
        kv = dispatch({"host": False, "core": True})                                                  # a plan from before the key: read as the core app's
        self.assertEqual(kv["sdk"], "true")
        print("PASS T303 S3: a core-only change runs no SDK lane; apps.sdk or the host lane (T239.6 D20) starts it, on a branch without a release")

    def test_main_publishes(self):
        kv = dispatch({"host": True, "core": False, "sdk": False}, MAIN, lookup=lambda *a, **k: False, docs_only=True)
        self.assertEqual((kv["sdk"], kv["sdk_release"]), ("true", "true"))                          # even a run that takes a package over builds the SDK it must publish
        kv = dispatch({"host": False, "core": True, "sdk": False}, MAIN, lookup=lambda *a, **k: True)
        self.assertEqual((kv["sdk"], kv["sdk_release"]), ("false", "false"))
        kv = dispatch({"host": True, "core": False, "sdk": False}, MAIN, lookup=lambda *a, **k: True)
        self.assertEqual((kv["sdk"], kv["sdk_release"]), ("true", "false"))                          # the host's link builds the SDK; a release that is there is not published
        kv = dispatch({"host": False, "core": False, "sdk": True}, {"GITHUB_EVENT_NAME": "push", "GITHUB_REF": "refs/heads/integration"}, lookup=lambda *a, **k: False)
        self.assertEqual((kv["sdk"], kv["sdk_release"]), ("true", "false"))                         # integration builds the SDK when it changed, publishes nothing
        print("PASS T303 S1, S2: the push to main without a release starts the SDK lane and names the release; integration builds and publishes nothing")

    def test_matrix_wiring(self):
        import yaml
        y = yaml.safe_load(open(os.path.join(ROOT, ".github", "workflows", "matrix.yml")))
        jobs = y["jobs"]
        for lane in ("host", "core"):
            need = jobs[lane]["needs"]
            self.assertIn("sdk-pin", need)
            self.assertIn("needs.sdk.result == 'skipped'", jobs[lane]["if"])
            steps = [s.get("with", {}).get("name") for s in jobs[lane]["steps"] if "download-artifact" in s.get("uses", "")]
            self.assertIn("sdk-pinned", steps)
        dl = [s for s in jobs["host"]["steps"] if "download-artifact" in s.get("uses", "") and s.get("with", {}).get("name") == "sdk"]   # T239.6 D20
        self.assertTrue(dl and dl[0]["with"]["path"].endswith("/handoff/sdk-run") and "needs.sdk.result == 'success'" in dl[0]["if"])
        self.assertIn("sdk_tests != 'false'", jobs["ovtest-emu"]["if"])
        self.assertNotIn("sdk-pinned", [s.get("with", {}).get("name") for s in jobs["package"]["steps"] if "download-artifact" in s.get("uses", "")])
        self.assertIn("refs/heads/main", jobs["sdk-release"]["if"])
        self.assertNotIn("refs/heads/integration", jobs["sdk-release"]["if"])
        self.assertEqual(jobs["sdk-pin-prs"]["needs"], ["dispatch", "sdk-release"])


def make_sdk(version="0.6.4", archives=("libtrxbase.a", "liblvgl.a")):
    """a tarball as tools/sdk_pack.sh makes it (the part the pin tool reads): trx64-sdk-<v>/VERSION and lib/*.a; returns (path, its dir)"""
    d = tempfile.mkdtemp()
    top = os.path.join(d, "trx64-sdk-" + version)
    os.makedirs(os.path.join(top, "lib"))
    for n in archives:
        open(os.path.join(top, "lib", n), "wb").write(n.encode())
    open(os.path.join(top, "VERSION"), "w").write("sdk %s\nbase_api 4.1\nabi_major 4\napi_headers_sha256 %s\ncommit abcdef12\nbase_archive_sha256 %s\n" % (
        version, "1" * 64, hashlib.sha256(b"libtrxbase.a").hexdigest()))
    tgz = os.path.join(d, "trx64-sdk-%s.tar.gz" % version)
    with tarfile.open(tgz, "w:gz") as t:
        t.add(top, arcname="trx64-sdk-" + version)
    return tgz, d


class Pin(unittest.TestCase):
    def setUp(self):
        self.tgz, self.d = make_sdk()
        self.sha = SP.sha256(self.tgz)
        self.wd = tempfile.mkdtemp()
        self.pin = os.path.join(self.wd, "sdk.pin")

        def download(repo, release, name, dest):
            if name == "SHA256SUMS":
                open(dest, "w").write("%s  %s\n%s  unzip.u2a\n" % (self.sha, os.path.basename(self.tgz), "2" * 64))
            else:
                open(dest, "wb").write(open(self.tgz, "rb").read())
        self.patches = [mock.patch.object(SP, "download", download), mock.patch.object(SP, "PIN", self.pin), mock.patch.object(SP, "SDKDIR", os.path.join(self.wd, ".sdk")),
                        mock.patch.object(SP, "BUILT", os.path.join(self.wd, ".sdk", "BUILT.json")), mock.patch.object(SP, "CURRENT", os.path.join(self.wd, ".sdk", "CURRENT"))]
        for p in self.patches:
            p.start()

    def tearDown(self):
        for p in self.patches:
            p.stop()

    def test_write_fetch_stage(self):
        SP.pin_release("sdk-0.6.4", "o/b")
        pin = SP.read_pin()
        self.assertEqual((pin["sdk_version"], pin["sdk_release"], pin["sdk_repository"], pin["sdk_tarball_sha256"], pin["source_commit"]),
                         ("0.6.4", "sdk-0.6.4", "o/b", self.sha, "abcdef12"))
        self.assertTrue(open(self.pin).read().startswith("# The TRX64 SDK our core lanes"))
        self.assertEqual(SP.read_pin(), pin)
        out = os.path.join(self.wd, "handoff", "sdk")
        SP.stage(out)
        self.assertEqual(sorted(os.listdir(out)), ["archives.sha256", "trx64-sdk-0.6.4.tar.gz"])
        want = "".join("%s  ./%s\n" % (hashlib.sha256(n.encode()).hexdigest(), n) for n in ("liblvgl.a", "libtrxbase.a"))     # what `sha256sum ./*.a` prints in lib/
        self.assertEqual(open(os.path.join(out, "archives.sha256")).read(), want)
        self.assertEqual(json.load(open(SP.BUILT))["sdk_release"], "sdk-0.6.4")
        self.assertTrue(SP.main(["--path"]) == 0)
        print("PASS T303 S3: tools/sdk_pin.py writes the pin from a release, fetches it with its SHA-256 and VERSION checked and stages the tarball and archives.sha256")

    def test_refuses_a_changed_tarball(self):
        SP.pin_release("sdk-0.6.4", "o/b")
        text = open(self.pin).read().replace(self.sha, "0" * 64)
        open(self.pin, "w").write(text)
        with self.assertRaises(SystemExit) as e:
            SP.fetch()
        self.assertIn("sha256", str(e.exception))


def local_repo(files, branch):
    """a bare repository with one commit on branch holding files {path: text}; returns its path"""
    work, bare = tempfile.mkdtemp(), tempfile.mkdtemp()
    run = lambda *a, cwd=work: subprocess.run(list(a), cwd=cwd, check=True, capture_output=True)   # noqa: E731
    run("git", "init", "-q", "-b", branch)
    for p, t in files.items():
        os.makedirs(os.path.dirname(os.path.join(work, p)) or work, exist_ok=True)
        open(os.path.join(work, p), "w").write(t)
    run("git", "add", "-A")
    run("git", "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "-m", "base")
    run("git", "clone", "-q", "--bare", work, bare, cwd=tempfile.gettempdir())
    return bare


STUB = 'import sys\nopen("sdk.pin", "w").write("pinned " + sys.argv[1] + "\\n")\n'
SHA = "c" * 40


class Prs(unittest.TestCase):
    def test_credentials(self):
        self.assertEqual(PR.credential("self", {"GITHUB_TOKEN": "g"})[0], "g")
        self.assertIsNone(PR.credential("self", {})[0])
        self.assertIsNone(PR.credential("self", {"REGISTRY_APP_ID": "1", "REGISTRY_APP_KEY": "k"})[0])    # the App is not installed on this repository
        tok, why = PR.credential("example", {"REGISTRY_APP_ID": "1", "REGISTRY_APP_KEY": "k", "GITHUB_TOKEN": "g"}, mint=lambda i, k, repo: "app-token-for-" + repo)
        self.assertEqual(tok, "app-token-for-trx64-mc/core-example")
        self.assertIn("trx64-mc-publisher", why)

        def refuse(*a):
            raise PR.PrError("Not Found")
        tok, why = PR.credential("example", {"REGISTRY_APP_ID": "1", "REGISTRY_APP_KEY": "k"}, mint=refuse)
        self.assertIsNone(tok)
        self.assertIn("Not Found", why)
        self.assertIsNone(PR.credential("example", {"GITHUB_TOKEN": "g"})[0])
        self.assertEqual(PR.branch_of("self", "sdk-0.6.4"), "sdk-pin/sdk-0.6.4")
        self.assertEqual(PR.branch_of("example", "sdk-0.6.4"), "sync/sdk-0.6.4")

    def test_app_token_request(self):
        calls = []

        def fake(method, url, token, body=None):
            calls.append((method, url, body))
            return {"id": 9} if method == "GET" else {"token": "inst"}
        with mock.patch.object(PR, "call", fake), mock.patch.object(PR, "app_jwt", lambda i, k: "jwt"):
            self.assertEqual(PR.app_token("1", "pem", "trx64-mc/core-example", api="https://x"), "inst")
        self.assertEqual(calls[0][:2], ("GET", "https://x/repos/trx64-mc/core-example/installation"))
        self.assertEqual(calls[1], ("POST", "https://x/app/installations/9/access_tokens",
                                    {"repositories": ["core-example"], "permissions": {"contents": "write", "pull_requests": "write"}}))

    def test_jwt(self):
        key = tempfile.NamedTemporaryFile(suffix=".pem", delete=False)
        key.close()
        subprocess.run(["openssl", "genrsa", "-out", key.name, "2048"], check=True, capture_output=True)
        jwt = PR.app_jwt(7, open(key.name).read(), now=1000)
        h, b, s = jwt.split(".")
        pad = lambda x: x + "=" * (-len(x) % 4)   # noqa: E731
        import base64
        self.assertEqual(json.loads(base64.urlsafe_b64decode(pad(h))), {"alg": "RS256", "typ": "JWT"})
        self.assertEqual(json.loads(base64.urlsafe_b64decode(pad(b))), {"iat": 940, "exp": 1540, "iss": "7"})
        pub = subprocess.run(["openssl", "rsa", "-in", key.name, "-pubout"], check=True, capture_output=True).stdout
        pf = tempfile.NamedTemporaryFile(suffix=".pub", delete=False)
        pf.write(pub)
        pf.close()
        sf = tempfile.NamedTemporaryFile(suffix=".sig", delete=False)
        sf.write(base64.urlsafe_b64decode(pad(s)))
        sf.close()
        r = subprocess.run(["openssl", "dgst", "-sha256", "-verify", pf.name, "-signature", sf.name], input=(h + "." + b).encode(), capture_output=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        for f in (key.name, pf.name, sf.name):
            os.unlink(f)

    def test_skip_without_credential(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            rc = PR.main(["--release", "sdk-0.6.4", "--sha", SHA], env={})
        self.assertEqual(rc, 0)
        self.assertEqual(out.getvalue().count("::warning::"), 2)
        self.assertIn("The release sdk-0.6.4 is published", out.getvalue())

    def test_self_pull_request_changes_only_the_pin(self):
        bare = local_repo({"sdk.pin": "old\n", "tools/sdk_pin.py": STUB, "other.txt": "x\n"}, "integration")
        opened, calls = [], []
        with mock.patch.object(PR, "open_pr", lambda *a, **k: opened.append(a) or {"html_url": "https://example/pr/1"}), \
                mock.patch.object(PR, "call", lambda *a, **k: calls.append(a) or {}), contextlib.redirect_stdout(io.StringIO()):
            rc = PR.main(["--release", "sdk-0.6.4", "--sha", SHA, "--only", "self"], env={"GITHUB_TOKEN": "t"}, urls={"self": bare})
        self.assertEqual(rc, 0)
        self.assertEqual(calls, [("POST", "https://api.github.com/repos/%s/actions/workflows/pipeline.yml/dispatches" % PR.SELF, "t", {"ref": "sdk-pin/sdk-0.6.4"})])
        repo, token, head, base, title, body = opened[0][0], opened[0][1], opened[0][2], opened[0][3], opened[0][4], opened[0][5]
        self.assertEqual((repo, head, base), (PR.SELF, "sdk-pin/sdk-0.6.4", "integration"))
        self.assertEqual(title, "sdk.pin: sdk-0.6.4")
        files = subprocess.run(["git", "diff", "--name-only", "integration", "sdk-pin/sdk-0.6.4"], cwd=bare, capture_output=True, text=True, check=True).stdout.split()
        self.assertEqual(files, ["sdk.pin"])
        print("PASS T303 S4: the pull request into integration (branch sdk-pin/<release>) holds sdk.pin and nothing else, and the pipeline is dispatched on that branch")

    def test_self_without_the_pr_setting_warns_and_still_runs(self):
        """the setting "Allow GitHub Actions to create and approve pull requests" is off: the branch is pushed, its run dispatched, a warning names the compare link"""
        bare = local_repo({"sdk.pin": "old\n", "tools/sdk_pin.py": STUB}, "integration")
        calls, out = [], io.StringIO()

        def refuse(*a, **k):
            raise PR.PrError("POST https://api.github.com/repos/x/pulls: HTTP 403 {\"message\":\"GitHub Actions is not permitted to create or approve pull requests.\"}")
        with mock.patch.object(PR, "open_pr", refuse), mock.patch.object(PR, "call", lambda *a, **k: calls.append(a) or {}), contextlib.redirect_stdout(out):
            rc = PR.main(["--release", "sdk-0.6.4", "--sha", SHA, "--only", "self"], env={"GITHUB_TOKEN": "t"}, urls={"self": bare})
        self.assertEqual(rc, 0)
        self.assertEqual(calls, [("POST", "https://api.github.com/repos/%s/actions/workflows/pipeline.yml/dispatches" % PR.SELF, "t", {"ref": "sdk-pin/sdk-0.6.4"})])
        self.assertIn("compare/integration...sdk-pin/sdk-0.6.4", out.getvalue())
        print("PASS T303 S4: without the repository setting the pin branch is pushed and run, and the pull request is left to a person (warning, green)")

    def test_example_pull_request_syncs_and_pins(self):
        stub_sync = 'import sys\nopen("synced.txt", "w").write(" ".join(sys.argv[1:]))\n'
        bare = local_repo({"sdk.pin": "old\n", "tools/sdk_pin.py": STUB, "tools/sync_from_multicore.py": stub_sync}, "main")
        opened = []
        with mock.patch.object(PR, "open_pr", lambda *a, **k: opened.append(a) or {"html_url": "https://example/pr/2"}), contextlib.redirect_stdout(io.StringIO()):
            rc = PR.main(["--release", "sdk-0.6.4", "--sha", SHA, "--only", "example", "--checkout", "/mc"], env={"REGISTRY_APP_ID": "1", "REGISTRY_APP_KEY": "k"}, urls={"example": bare}, mint=lambda i, k, r: "t")
        self.assertEqual(rc, 0)
        self.assertEqual((opened[0][0], opened[0][2], opened[0][3]), (PR.EXAMPLE, "sync/sdk-0.6.4", "main"))
        files = sorted(subprocess.run(["git", "diff", "--name-only", "main", "sync/sdk-0.6.4"], cwd=bare, capture_output=True, text=True, check=True).stdout.split())
        self.assertEqual(files, ["sdk.pin", "synced.txt"])         # the sync and the pin in one commit
        shown = subprocess.run(["git", "show", "sync/sdk-0.6.4:synced.txt"], cwd=bare, capture_output=True, text=True, check=True).stdout
        self.assertEqual(shown, "%s --multicore /mc" % SHA)
        self.assertEqual(subprocess.run(["git", "rev-list", "--count", "main..sync/sdk-0.6.4"], cwd=bare, capture_output=True, text=True).stdout.strip(), "1")
        print("PASS T303 S5: the example's pull request is one commit: its sync from this commit and its sdk.pin")


if __name__ == "__main__":
    unittest.main()
