#!/usr/bin/env python3
"""T303 D2, D3 (T261 P2): ci/publish_sdk.py on a fake builds repository (ci/fakegh.py). Happy path: a push to main whose version has no release publishes sdk-<version> as a
release (not a pre-release) with the tarball, the .u2a files and a SHA256SUMS (the lane's coreapp.map and SHA256SUMS are not published) and reports published=true; the next
push to main with the same version, even a changed package, publishes nothing (published=false); another version is its own release; integration, a feature branch and a
tag publish nothing. Unit and happy path."""
import hashlib
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from fakegh import FakeGH  # noqa: E402
import publish_release as R  # noqa: E402
import publish_sdk as S  # noqa: E402

SHA = "c" * 40
sha = lambda b: hashlib.sha256(b).hexdigest()


def lane_dir(tar=b"sdk-one", version="0.4.7", miniz=b"mz"):
    d = tempfile.mkdtemp()
    files = {"trx64-sdk-%s.tar.gz" % version: tar, "miniz.u2a": miniz, "unzip.u2a": b"un", "coreapp.map": b"map"}
    for n, b in files.items():
        open(os.path.join(d, n), "wb").write(b)
    open(os.path.join(d, "SHA256SUMS"), "w").write("".join("%s  ./%s\n" % (sha(b), n) for n, b in sorted(files.items())))
    return d


class SdkTest(unittest.TestCase):
    def setUp(self):
        self.gh = FakeGH().start()
        R.time.sleep = lambda s: None
        vf = tempfile.NamedTemporaryFile("w", suffix="SDK_VERSION", delete=False)
        vf.write("0.4.7\n")
        vf.close()
        self.vf = vf.name
        self.env = {"BUILDS_TOKEN": "t", "PUBLISH_API": self.gh.base, "MC_BUILDS_REPO": self.gh.repo, "CI_BRANCH": "main", "CI_REF_TYPE": "branch"}
        self.log = []

    def tearDown(self):
        self.gh.stop()
        os.unlink(self.vf)

    def run_s(self, d, sha_=SHA, env=None):
        return S.main(["--dir", d, "--sha", sha_, "--version-file", self.vf], dict(self.env, **(env or {})), log=self.log.append)

    def test_publish_once(self):
        out = tempfile.NamedTemporaryFile("w", delete=False)
        out.close()
        self.env["GITHUB_OUTPUT"] = out.name
        self.assertEqual(self.run_s(lane_dir()), 0)
        r = self.gh.releases["sdk-0.4.7"]
        self.assertFalse(r["draft"])
        self.assertFalse(r["prerelease"])
        self.assertEqual(sorted(r["files"]), ["SHA256SUMS", "miniz.u2a", "trx64-sdk-0.4.7.tar.gz", "unzip.u2a"])
        self.assertEqual(dict(l.split("  ")[::-1] for l in r["files"]["SHA256SUMS"].decode().split("\n") if l)["trx64-sdk-0.4.7.tar.gz"], sha(b"sdk-one"))
        self.assertEqual(open(out.name).read(), "published=true\nrelease=sdk-0.4.7\n")
        n = len(self.gh.releases)
        self.log.clear()
        open(out.name, "w").close()
        self.assertEqual(self.run_s(lane_dir(tar=b"sdk-two"), sha_="d" * 40), 0)         # a later push to main, the same version, another package
        self.assertEqual(len(self.gh.releases), n, "one release per version")
        self.assertTrue(any("already released" in l and "sdk-0.4.7" in l for l in self.log), self.log)
        self.assertEqual(open(out.name).read(), "published=false\nrelease=sdk-0.4.7\n")
        os.unlink(out.name)

    def test_other_version_and_refs(self):
        self.gh.add_release("sdk-0.4.6", {"trx64-sdk-0.4.6.tar.gz": b"sdk-one", "SHA256SUMS": ("%s  trx64-sdk-0.4.6.tar.gz\n" % sha(b"sdk-one")).encode()})
        n = len(self.gh.releases)
        for env in ({"CI_BRANCH": "feature"}, {"CI_BRANCH": "integration"}, {"CI_BRANCH": "t239.3"}, {"CI_BRANCH": "v1.0.0", "CI_REF_TYPE": "tag"}):
            self.assertEqual(self.run_s(lane_dir(tar=b"sdk-three"), sha_="a" * 40, env=env), 0)
            self.assertEqual(len(self.gh.releases), n, env)
        self.run_s(lane_dir())
        self.assertIn("sdk-0.4.7", self.gh.releases, "another version's release does not count")

    def test_wrong_package_is_refused(self):
        with self.assertRaises(R.PublishError):
            self.run_s(lane_dir(version="0.4.6"))


if __name__ == "__main__":
    unittest.main()
