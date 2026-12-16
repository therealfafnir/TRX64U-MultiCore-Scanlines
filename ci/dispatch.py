#!/usr/bin/env python3
"""T239.5 D9: the dispatcher of the matrix - what this push has to do. It runs after ci/plan.sh (plan.json: what the push changed) in the first job of
.github/workflows/matrix.yml and decides the lanes and their steps (D8): the core lanes are the cores that moved to the SDK (a TOML B of their own,
tools/core_toml.py lanes: a partial core, or a large core with its flat bitstream, T213.3 P5). A lane that runs and whose inputs did not change is served
from its content-keyed caches (the images stage key, the app test units, the bitstream releases); the sims run on demand only (ci/select.sh sims-tier > 0:
a release/* branch, "[sims]" or the dispatch input; not integration since T239.5 D30), one leg per bench owner the plan names (host, core:<id>, large:<id>).

T239.5 D22: this is the only pipeline. The matrix owns the work order and the vivado click (T265 P5); the host gateware is its own job (host-bits: key, fetch,
report) whenever the whole package is made or the plan changes host/ or the aux designs.

The whole package (D14) is made where the plan's scope is full (main, integration, integ-*, release/*, v* tags) or the update files are asked for (--update yes):
every lane runs. On any other branch only the lanes the push touched start (the D2 addendum: an app change drags no core in): the core lanes of ci/orchestrate.py
matrix_lanes (a core the plan names, its sources or its app; every core lane when the application tests changed or the plan has no base - the same rule names their
bitstreams in the work order), the SDK lane when the inputs of the SDK package changed (plan apps.sdk) or a .cor leg needs the shared image or the host lane runs (T303 D6: the core lanes build against
the pinned SDK release, sdk.pin; T239.6 D20: the host lane links this run's SDK package), the host menu lane when the host app changed or the lane of the core whose .cor it
runs (ci/orchestrate.py HOST_EMU_CORE) runs. The cores that have no lane of their own get their .cor from a cor leg on such a branch (cor_legs, ci/orchestrate.py order_cors).
Nothing touched: no lane, no matrix work. A documentation-only plan (D2.1): no lane, no lint leg, no package.

  ci/dispatch.py <plan.json> --tier N [--update yes|no] [--promote yes|no]
      --promote yes (T276 P1, P1a: ci/promote.py found a package to take over): the run builds nothing - no lane (the SDK lane of a push to main that must publish the SDK release
      excepted), no lint, no test, no bitstream, no package, no update;
      the job promote of the matrix stamps the package it takes over, and the pre-release job publishes it
      prints `key=value` lines for $GITHUB_OUTPUT: cores, lint_groups, lane_targets (host, core:<id> or large:<id>: the bitstream targets of this run's lanes), cor_legs (the
      targets of the cor jobs), order_targets (the work order's targets: ci/orchestrate.py order_cors), sim_owners (JSON lists), sims_tier, run_tests (false: T293, a push of version files only - no test job), host_emu_core (the core the host
      menu lane's emulator test runs), and sdk, sdk_release (T303 D2, D3: a push to main whose SDK version has no release yet: the SDK lane runs whatever the plan says, the job
      sdk-release publishes it; ci/sdk_release.py), host, package, host_bits, update, apptests (true or false; host_bits: the matrix job host-bits builds and keeps the host
      gateware, T265 P5; update: the update files are built; apptests: the job apptests runs); and appends tables 1 and 2 of the run's summary (T239.5 D23: what changed,
      where this run goes; env CI_TESTS false = a run without tests) to $GITHUB_STEP_SUMMARY when set
      T300 D6: tree (git rev-parse HEAD^{tree}), tested_by (a run id, or empty) and fundamental (the plan's: the marker records it, §5.7). A run that would test
      asks GitHub for the artifact green-tree-<tree> (env GH_TOKEN, GITHUB_REPOSITORY, GITHUB_API_URL, GITHUB_RUN_ID; the matrix job green leaves it when lint, the
      key tests and the apptests were green on that tree): found on a push or a dispatch of this repository, the run takes that result - lint_groups [], tested_by
      the run id, the summary names that run, and apptests false unless the marker says its run did not do what this plan wants (no apptests job, no benches
      on a fundamental plan, or a tier below the integration tier this run would run: keeps_apptests, §5.7, §5.8; of several markers the first that does what
      this plan wants is taken, else the newest); not found, left only by a fork's pull-request run or by this run (or no token, an API error) = everything as before
"""
import io
import json
import os
import subprocess
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import base_cor as BC  # noqa: E402
import orchestrate as O  # noqa: E402
import sdk_release as SR  # noqa: E402
from plan import VERSION_FILES, fundamental_specs  # noqa: E402

def moved_cores():
    """(name, kind) of the cores that moved to the SDK: kind dfx (a partial on the host bitstream) or large (its own flat bitstream)."""
    out = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "core_toml.py"), "lanes"], capture_output=True, text=True, check=True).stdout
    lanes = [tuple(row.split()) for row in out.splitlines() if row.strip()]
    bad = [e for e in lanes if len(e) != 2 or e[1] not in ("dfx", "large")]
    if bad:
        raise SystemExit("dispatch: tools/core_toml.py lanes printed %r" % (bad[:2],))
    return lanes


target = O.lane_target     # the bitstream target of a core lane: core:<id> or large:<id>


def sim_owners(plan, tier):
    """every bench owner the plan names a bench of in this tier (ci/orchestrate.py sim_benches); none without a tier"""
    return sorted(O.sim_benches(plan, tier)) if tier > 0 else []


GREEN = BC.GREEN          # T300 D6: the artifact of a run whose lint, key tests and apptests were green, by its tree (matrix.yml job green)


def tree_of():
    """the tree of the checked-out commit (the head of a pull request, else the pushed commit: the dispatch job's checkout); empty when git cannot say"""
    r = subprocess.run(["git", "-C", ROOT, "rev-parse", "HEAD^{tree}"], capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 else ""


def gh_get():
    """(GitHub's API below /repos/<repo>/ (ci/base_cor.py api), the download of an artifact's zip (ci/base_cor.py download)), or (None, None) without a token
    or a repository"""
    token, repo = os.environ.get("GH_TOKEN", ""), os.environ.get("GITHUB_REPOSITORY", "")
    if not token or not repo:
        return None, None
    root = os.environ.get("GITHUB_API_URL", "https://api.github.com").rstrip("/")
    return lambda path: BC.api("%s/repos/%s/%s" % (root, repo, path), token), lambda url: BC.download(url, token)


def marker_of(dl, art):
    """T300 §5.7: the lines `<key> <value>` of green-tree.txt in the marker artifact (matrix.yml job green: tree, commit, run, ref, event, fundamental, apptests,
    benches) as a dict, or None when it cannot be read (no download, an error, an archive without it)"""
    if dl is None:
        return None
    try:
        z = zipfile.ZipFile(io.BytesIO(dl(art["archive_download_url"])))
        name = next(n for n in z.namelist() if os.path.basename(n) == "green-tree.txt")
        return dict(l.split(" ", 1) for l in z.read(name).decode("utf-8", "replace").splitlines() if " " in l)
    except Exception:       # a marker that cannot be read says nothing about the apptests: the caller keeps them
        return None


def green_run(get, tree, repo, dl=None, keep=None):
    """T300 D6: (run, "") - a run of <repo> (GITHUB_REPOSITORY) that left the artifact green-tree-<tree> with this tree checked out (ci/base_cor.py
    green_runs: any branch; only a push or a dispatch of this repository's pipeline.yml counts, so a fork's pull request runs everything), its marker's lines
    in run["marker"] (marker_of; None = unreadable) - or (None, why). keep (§5.8): run -> why this run would still run the apptests job (keeps_apptests); the
    newest marker for which it says "" is taken, else the newest marker (without keep: the newest). Never raises: an API error or an answer of the wrong shape
    is (None, the error)."""
    if not tree:
        return None, "the tree of HEAD is unknown"
    if not repo:
        return None, "the repository is unknown"
    try:
        newest = None
        for run, art in BC.green_runs(get, tree, repo):
            g = dict(run, marker=marker_of(dl, art))
            if keep is None or not keep(g):
                return g, ""
            newest = newest or g
        if newest:
            return newest, ""
        return None, "no run of %s left %s%s" % (repo, GREEN, tree[:12])
    except Exception as e:      # whatever GitHub answers (an error, a body that is no dict): no green run, everything is tested
        return None, "the artifacts of GitHub could not be read (%s: %s)" % (type(e).__name__, e)


def integration_tier(plan, specs=None):
    """T300 §5.8: whether ci/apptests.sh (tier auto, as ci/render.sh calls it) would run the integration tier on this run: True, False, or None when this
    checkout cannot say (the base is not here, git fails). Its rule (ci/apptests.sh, tier auto): no diff base; the branch (CI_BRANCH) main or HEAD; or a path
    of ci/fundamental.txt [all] + [apptests] (specs: these by default) that exists and has a file that differs from the plan's base (the apptests job's base,
    plan.json base.commit). That job's checkout is this commit and clean, so its working tree is HEAD here."""
    base = (plan.get("base") or {}).get("commit") or ""
    if not base or base == "none":
        return True
    if (os.environ.get("CI_BRANCH") or plan.get("branch") or "") in ("main", "HEAD"):
        return True
    git = lambda *a: subprocess.run(["git", "-C", ROOT] + list(a), capture_output=True, text=True)   # noqa: E731
    if git("cat-file", "-e", base + "^{commit}").returncode != 0:
        return None
    for spec in fundamental_specs("apptests") if specs is None else specs:
        if not os.path.exists(os.path.join(ROOT, spec)):
            continue            # as ci/apptests.sh: a path that is not there (or a pathspec with magic) counts nothing
        r = git("diff", "--name-only", base, "HEAD", "--", spec)
        if r.returncode != 0:
            return None
        if r.stdout.strip():
            return True
    return False


INTEGRATION_TIERS = ("integration", "nightly")     # ci/apptests.sh: nightly is the integration tier with the caches ignored


def keeps_apptests(plan, green, integ=None):
    """T300 §5.7: why a run that takes the green result of its tree still runs the apptests job, or "" (it does not). A marker stands for what its run did:
    the apptests job runs where this run's plan wants the apptests (ci/orchestrate.py wants_apptests) and the marker's run ran none, or wants the render and file
    benches (the plan's fundamental, ci/render.sh) and the marker's run ran none. Integration is full scope (fundamental always): a branch run that did not
    run them leaves them to integration. §5.8: or this run would run the integration tier (integ: integration_tier, True) and the marker's run ran another
    (its line tier; none in an older marker); integ None (this run cannot say): so on a fundamental plan."""
    if not O.wants_apptests(plan):
        return ""
    m = green.get("marker")
    if m is None:
        return "its marker could not be read"
    if m.get("apptests") != "true":
        return "its run ran no apptests job"
    if plan.get("fundamental", True) and m.get("benches") != "true":
        return "its run ran no render and file benches, and this run's plan is fundamental"
    tier = m.get("tier") or "unknown"
    if tier not in INTEGRATION_TIERS:
        if integ:
            return "its run ran the apptests at the %s tier, and this run's diff to its base runs the integration tier (ci/apptests.sh)" % tier
        if integ is None and plan.get("fundamental", True):
            return ("its run ran the apptests at the %s tier, and whether this run runs the integration tier cannot be told here (git cannot diff against the base in this "
                    "checkout), and this run's plan is fundamental" % tier)
    return ""


ON, OFF = "\U0001F7E2", "\u26AA"      # T239.5 D23: green = changed / runs, white = unchanged / not in this run


def overview(plan, lanes, run, owners, sdk, host, package, host_bits, cor_legs, docs, tests, promote=False, vonly=False, green=None, keep=""):
    """T239.5 D23: tables 1 (what changed) and 2 (where this run goes) of the run's summary; the summary job adds table 3 (the result).
    green (T300 D6): the run whose lint, key tests and apptests this run takes - its lint cells and the tree checks' test cell are white, a line names the run;
    keep (§5.7): why this run still runs the apptests job (keeps_apptests), or empty."""
    mark = lambda b: ON if b else OFF
    lint_on = tests and not green        # T293: lint stays on a version-only push; the tests do not. T300 D6: no lint on a tree tested green
    tests = tests and not vonly
    apps = plan.get("apps") or {}
    named = set(plan.get("dfx", [])) | set(plan.get("large", []))
    started = {c for c, _ in run}
    out = ["## This run (T239.5 D23)", "",
           "Branch %s, base %s, %s changed code files%s." % (plan.get("branch"), ((plan.get("base") or {}).get("commit") or "none")[:8],
                                                            plan.get("changed"), ", documentation only" if plan.get("docs_only") else ""), "",
           "### 1 What changed", "", "| | part | |", "|---|---|---|",
           "| %s | host gateware | |" % mark(plan.get("host")),
           "| %s | aux designs (ddr2_test, hdmi_test) | |" % mark(plan.get("aux")),
           "| %s | host menu app | |" % mark(apps.get("host")),
           "| %s | core app (every core's .cor carries it) | |" % mark(apps.get("core")),
           "| %s | application tests | every core lane runs when they change |" % mark(plan.get("tests"))]
    for c, k in lanes:
        why = "its own sources" if c in named else ""
        if not why and c in started:
            if plan.get("all"):
                why = "no base: everything"
            elif plan.get("tests"):
                why = "the application tests changed"
            elif apps.get("core"):
                why = "the core app changed"
            elif k == "dfx" and plan.get("host"):
                why = "the host changed (its partial is placed on it)"
            elif apps.get("host") and c == O.HOST_EMU_CORE:
                why = "the host menu's emulator test runs with its .cor"
            elif c not in named and not any(c in (plan.get("lanes") or {}).get(x, []) for x in ("dfx", "large")):
                why = "its .cor is not in the base's package (D24)"
        out.append("| %s | %s (%s) | %s |" % (mark(c in named or c in started), c, k, why))
    out += ["", "### 2 Where this run goes", "",
            "| lane | lint | tests | build | bitstream | emulator | package |", "|---|---|---|---|---|---|---|"]
    t = lambda b: mark(b and tests)
    lint = lambda b: mark(b and lint_on)     # T293: lint runs on a version-only push, the tests do not
    out.append("| tree checks, key tests | %s | %s | | | | |" % (lint(not docs), t(not docs and not green)))
    out.append("| SDK | %s | %s | %s | | %s | %s |" % (lint(sdk), t(sdk), mark(sdk), t(sdk), mark(sdk)))
    out.append("| host menu | %s | %s | %s | | %s | %s |" % (lint(host), t(host), mark(host), t(host), mark(host)))
    out.append("| host gateware | | %s | | %s | | |" % (t(host_bits and "host" in owners), mark(host_bits)))
    for c, k in lanes:
        r = c in started
        note = "" if r else (" from the base's package (D24)" if package else "")
        out.append("| %s | %s | %s | %s | %s | %s | %s%s |" % (c, lint(r), t(r), mark(r), mark(r), t(r), mark(r), note))
    if cor_legs:
        out.append("| .cor without a lane: %s | | | %s | | | %s |" % (" ".join(cor_legs), ON, ON))
    out.append("| whole package | | | | | | %s |" % mark(package))
    sims = [o for o in owners if o != "host"]
    if sims:
        out.append("| benches of %s | | %s | | | | |" % (" ".join(sims), t(True)))
    if promote:
        out += ["", "Nothing is built on this run: the package of another run is taken over and stamped (T276, the job promote)."]
    if green:
        out += ["", "T300 D6: lint, the key tests%s do not run: this tree (%s) was tested green by run [%d](%s) (%s of %s, commit %s). The lanes' "
                "own test steps run as before.%s" % (
                    "" if keep else " and the apptests", (green.get("head_commit") or {}).get("tree_id", "")[:12], green["id"], green.get("html_url", ""),
                    green.get("event", "?"), green.get("head_branch", "?"), (green.get("head_sha") or "")[:8],
                    " The apptests job runs (T300 §5.7): %s; its suites take that run's test cache." % keep if keep else "")]
    src = (plan.get("base") or {}).get("source") or ""
    if vonly and promote:
        pass
    elif vonly and not lint_on:
        out += ["", "T293: this push changes only version files; no test runs here anyway (a push to main or a v* tag, T239.1 D51)."]
    elif vonly:
        tested = src.startswith("last green run")
        out += ["", "No tests on this run (T293): this push changes only version files (%s; a core.toml only in its version line) and documentation. The version is "
                "compiled into the applications, so they are built and packed. Lint still runs. Base: %s%s" % (
                    ", ".join(VERSION_FILES), src or "none",
                    "; the code is the code that run tested." if tested else "; not a green run of this branch, so this code may not have been tested by this pipeline.")]
    elif not tests:
        out += ["", "No tests on this run (a push to main or a v* tag, T239.1 D51)."]
    return "\n".join(out)


def touched(plan, lanes):
    """On a feature branch: the core lanes the push touched (ci/orchestrate.py matrix_lanes, the rule the work order uses too), and
    whether the SDK lane and the host menu lane run: the SDK lane when the inputs of the SDK package changed (the plan's apps.sdk, T303 D6; the core lanes
    build against the pinned release, sdk.pin; main() adds it for the host lane, T239.6 D20), the host lane when the host app changed or the lane of the core that lane runs with starts."""
    run = O.matrix_lanes(plan, lanes)
    apps = plan.get("apps") or {}
    host = bool(apps.get("host") or O.HOST_EMU_CORE in [c for c, _ in run])
    return run, sdk_inputs(plan), host


def sdk_inputs(plan):
    """T303 D6: the inputs of the SDK package changed (plan apps.sdk). A plan from before the key (no sdk in apps) is read as the core app's."""
    apps = plan.get("apps") or {}
    return bool(apps["sdk"] if "sdk" in apps else apps.get("core"))


def main(argv, get=None, dl=None, sdk_lookup=SR.release_exists):
    """get, dl: GitHub's API below /repos/<repo>/ and the download of an artifact's zip (T300 D6; default gh_get(): GH_TOKEN, GITHUB_REPOSITORY)
    sdk_lookup: whether the builds repository has the release sdk-<version> (ci/sdk_release.py release_exists)"""
    o = {"--tier": None, "--update": "no", "--promote": "no"}
    rest = list(argv[1:])
    while rest:
        k = rest.pop(0)
        if k in o and rest:
            o[k] = rest.pop(0)
        else:
            o["--tier"] = None
            break
    if not argv or o["--tier"] is None or o["--update"] not in ("yes", "no") or o["--promote"] not in ("yes", "no"):
        print(__doc__, file=sys.stderr)
        return 2
    plan_path, tier, update = argv[0], int(o["--tier"]), o["--update"] == "yes"
    plan = json.load(open(plan_path))
    if plan.get("version") != 1:
        print("dispatch: %s is no plan.json of version 1" % plan_path, file=sys.stderr)
        return 1
    lanes = moved_cores()
    promote = o["--promote"] == "yes"
    vonly = bool(plan.get("version_only")) and not plan.get("docs_only")     # T293: version files only - the lanes build and pack, no test job runs
    docs = bool(plan.get("docs_only")) or promote          # T276: a run that takes a package over starts nothing, as a documentation-only one
    package = not docs and (plan.get("scope", "full") == "full" or update)
    # the cor jobs: the .cor of a core without a lane of its own, on a branch that makes no package (the package packs every core)
    cor_legs = [] if docs or package else O.order_cors(plan, matrix=False)
    if docs:
        run, sdk, host = [], False, False
    elif package:
        run, sdk, host = lanes, True, True
        # T239.5 D24: a lane the plan does not start runs only when the base's package has no .cor of it (ci/base_cor.py filled CI_BASE_COR)
        base = os.environ.get("CI_BASE_COR", "")
        if base and os.path.isdir(base):
            started = {c for c, _ in touched(plan, lanes)[0]}
            run = [(c, k) for c, k in lanes if c in started or not os.path.isfile(os.path.join(base, c + ".cor"))]
    else:
        run, sdk, host = touched(plan, lanes)
        sdk = sdk or bool(cor_legs)           # the cor jobs take the shared image of the SDK lane
    # T303 D2, D3: the push to main that has to publish sdk-<version> builds the package, whatever else it takes over (the promoted package of the same tree has none of the
    # SDK lane's files), and says so to the job sdk-release
    sdk_release = SR.due_here(lookup=sdk_lookup)
    sdk = sdk or sdk_release
    # T239.6 D20: the host lane links this run's SDK package, so the SDK lane builds it whenever the host lane runs; its tests (steps 2 and 7, the job ovtest-emu) run only
    # where the SDK lane would have run without the host (Alex: no more emulator, sims and benches than needed)
    sdk_tests = sdk
    sdk = sdk or host
    cores = [c for c, _ in run]
    targets = [target(c, k) for c, k in run]
    # T265 P5: the host gateware (job host-bits): whenever the whole package is made (it carries the host) or the plan changes the host or aux designs; the target
    # `host` names it in the work order (ci/order.py), and in the order of this run
    host_bits = not docs and (package or bool(plan.get("host") or plan.get("aux")))
    if host_bits:
        targets = ["host"] + targets
    owners = [] if docs or vonly else sim_owners(plan, tier)
    from_base = [c for c, _ in lanes if package and c not in cores]
    # T300 D6: a test result belongs to the tree. A run that would lint and test asks for a green run of the same tree; found, it runs neither lint nor the key tests,
    # and the apptests only for what the marker's run did not do (§5.7, §5.8, keeps_apptests) (a push to main or a v* tag tests nothing anyway, T239.1 D51; a
    # version-only push no test, T293)
    tests_on = os.environ.get("CI_TESTS", "true") != "false"
    tree, green, keep = tree_of(), None, ""
    if not docs and not vonly and tests_on:
        if get is None:
            get, dl = gh_get()
        why = "no token or repository"
        if get:
            integ = integration_tier(plan) if O.wants_apptests(plan) else False      # §5.8: the tier ci/apptests.sh would run here (keeps_apptests)
            keep_of = lambda g: keeps_apptests(plan, g, integ)     # noqa: E731
            green, why = green_run(get, tree, os.environ.get("GITHUB_REPOSITORY", ""), dl, keep_of)
            keep = keep_of(green) if green else ""
        print("dispatch: T300 D6: " + ("the tree %s was tested green by run %d (%s): lint and the key tests do not run, %s" % (
            tree[:12], green["id"], green.get("head_branch", "?"), "the apptests run: " + keep if keep else "nor the apptests")
            if green else "%s: lint, the key tests and the apptests run" % why), file=sys.stderr)
    out = {"from_base": from_base, "cores": cores,
           "lint_groups": [] if docs or green else ["tree", "sdk", "host"] + ["core:" + c for c in cores] + (["rtlchk"] if plan.get("rtlchk") else []),
           "lane_targets": targets, "cor_legs": cor_legs, "order_targets": [] if docs else O.order_cors(plan, True), "sim_owners": owners}
    for k, v in out.items():
        print("%s=%s" % (k, json.dumps(v, separators=(",", ":"))))
    print("sims_tier=%d" % tier)
    print("host_emu_core=%s" % O.HOST_EMU_CORE)
    print("promote=%s" % ("true" if promote else "false"))
    print("run_tests=%s" % ("false" if vonly else "true"))
    print("tree=%s" % tree)
    print("tested_by=%s" % (green["id"] if green else ""))
    for k, v in (("sdk", sdk), ("sdk_tests", sdk_tests), ("sdk_release", sdk_release), ("host", host), ("package", package), ("host_bits", host_bits), ("update", not docs and update),
                 ("apptests", not docs and not vonly and (not green or bool(keep)) and O.wants_apptests(plan)),
                 ("fundamental", plan.get("fundamental", True))):      # §5.7: the marker of the job green records it (ci/render.sh runs the benches on it)
        print("%s=%s" % (k, "true" if v else "false"))
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a") as fh:
            fh.write(overview(plan, lanes, run, owners, sdk, host, package, host_bits, cor_legs, docs, tests_on, promote, vonly, green, keep) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
