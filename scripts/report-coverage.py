#!/usr/bin/env python3
"""Report honest, separately gated host-test coverage. No private inputs.

Python: coverage.py executable statements and branches. C++: unique instrumented
source lines from GCC JSON, merged across test binaries (not averaged per test).
"""
import argparse
import gzip
import json
import os
from pathlib import Path
import sys

PYTHON_GROUPS = {
    "Deployment Python": (85, 65, ("scripts/goblin-lcd2/deploy.py", "scripts/goblin-lcd2/release.py")),
    "King deployment Python": (85, 65, ("scripts/goblin-king/management.py", "scripts/goblin-king/ota.py", "scripts/goblin-king/release.py")),
    "Console Python": (80, 75, ("firmware/cyd/lcd_console.py", "firmware/cyd/art_pack.py")),
}
PYTHON_FILE_MIN = 80
CPP_MIN = 90
CPP_FILE_MIN = 65
CPP_PREFIX = "firmware/cyd/include/"
# Require all existing host-testable headers so dropping a test cannot produce
# an artificially high aggregate. Any additional instrumented headers also count.
CPP_REQUIRED = tuple(CPP_PREFIX + name + ".h" for name in (
    "activity_ota", "anim5_projectiles", "art_animation", "art_pack", "camp_care", "camp_danger", "camp_life", "rescue_recruitment",
    "camp_motion", "chieftain_activation", "chieftain_combat", "chieftain_equipment", "chieftain_growth", "chieftain_training", "clearing", "combat_foreground", "encounter_packs", "game_identity", "king_game_view", "inner_circle", "inner_circle_archetypes", "inner_circle_camp", "inner_circle_panel", "pixel_ui", "lift", "living_world", "multiplayer_features", "patrol_policy", "living_encounters", "living_defense", "living_legendary", "local_tribe", "tribe_training", "nearby", "radio_wire", "rival_challenge", "rival_coop", "rival_discovery", "rival_envelope", "rival_handshake", "rival_hkdf", "rival_live", "rival_live_wire", "rival_projection", "rival_rally", "rival_revision", "rival_runtime_policy", "rival_session", "rival_snapshot", "save_migration", "sleep_policy", "tribal_combat", "warband", "warband_recruitment", "wilderness",
))


def relative_path(root, name, cwd=None):
    path = (Path(cwd or root) / name).resolve()
    return path.relative_to(root).as_posix() if path.is_relative_to(root) else None


def metric(covered, total):
    if not 0 <= covered <= total or total <= 0:
        raise ValueError("Missing or invalid coverage denominator")
    return {"covered": covered, "total": total, "percent": 100 * covered / total}


def cpp_lines(root, gcov_dir):
    result = {}
    for path in sorted(gcov_dir.glob("*.gcov.json.gz")):
        with gzip.open(path, "rt") as stream:
            data = json.load(stream)
        for entry in data["files"]:
            name = relative_path(root, entry["file"], data["current_working_directory"])
            if not name or not name.startswith(CPP_PREFIX):
                continue
            lines = result.setdefault(name, {})
            for line in entry["lines"]:
                number = line["line_number"]
                # The same header may be emitted by multiple test executables.
                # A line counts once in the denominator, and is covered if any
                # executable executes it. Do not sum duplicate denominators.
                lines[number] = lines.get(number, False) or line["count"] > 0
    return result


def build_report(root, python_json, gcov_dir):
    failures, groups, files = [], [], {}
    data = json.loads(python_json.read_text())
    if data.get("meta", {}).get("branch_coverage") is not True:
        raise ValueError("Python branch coverage not collected")
    py_files = {relative_path(root, name): entry for name, entry in data["files"].items()}

    def floor(label, value, minimum):
        if value["covered"] * 100 < minimum * value["total"]:
            failures.append(f"{label}: {value['percent']:.2f}% below {minimum}%")

    for group, (line_min, branch_min, required_names) in PYTHON_GROUPS.items():
        names = required_names
        if group in ("Deployment Python", "King deployment Python"):
            # Every new production .py file in the deployment subtree is in
            # scope, including unimported modules. Tests are never counted.
            deployment = root / ("scripts/goblin-lcd2" if group == "Deployment Python" else "scripts/goblin-king")
            extra = sorted(p.relative_to(root).as_posix() for p in deployment.rglob("*.py")
                           if not p.name.startswith("test_") and p.relative_to(root).as_posix() not in names)
            names = (*names, *extra)
        missing = [n for n in names if n not in py_files]
        if missing:
            raise ValueError("Missing Python source coverage: " + ", ".join(missing))
        total_lines = covered_lines = total_branches = covered_branches = 0
        for name in names:
            entry = py_files[name]
            s = entry["summary"]
            line = metric(s["covered_lines"], s["num_statements"])
            branch = metric(s["covered_branches"], s["num_branches"]) if s["num_branches"] else None
            files[name] = {"group": group, "lines": line, "branches": branch,
                           "missing_lines": entry["missing_lines"],
                           "missing_branches": entry["missing_branches"]}
            floor(name + " lines", line, PYTHON_FILE_MIN)
            total_lines += s["num_statements"]
            covered_lines += s["covered_lines"]
            total_branches += s["num_branches"]
            covered_branches += s["covered_branches"]
        line = metric(covered_lines, total_lines)
        branch = metric(covered_branches, total_branches)
        floor(group + " lines", line, line_min)
        floor(group + " branches", branch, branch_min)
        groups.append({"name": group, "lines": line, "branches": branch,
                       "line_min": line_min, "branch_min": branch_min})

    lines = cpp_lines(root, gcov_dir)
    missing = [n for n in CPP_REQUIRED if not lines.get(n)]
    if missing:
        raise ValueError("Missing C++ header coverage: " + ", ".join(missing))
    c_total = c_covered = 0
    for name, hits in sorted(lines.items()):
        if not hits:
            continue
        line = metric(sum(hits.values()), len(hits))
        files[name] = {"group": "C++ host logic", "lines": line, "branches": None,
                       "missing_lines": sorted(n for n, covered in hits.items() if not covered)}
        floor(name + " lines", line, CPP_FILE_MIN)
        c_total += line["total"]
        c_covered += line["covered"]
    line = metric(c_covered, c_total)
    floor("C++ host logic lines", line, CPP_MIN)
    groups.append({"name": "C++ host logic", "lines": line, "branches": None, "line_min": CPP_MIN, "branch_min": None})
    return {"schema": 1, "passed": not failures, "failures": failures, "groups": groups, "files": files,
            "per_file_line_min": {"Python": PYTHON_FILE_MIN, "C++": CPP_FILE_MIN}}


def markdown(report):
    def display(value):
        return f"{value['percent']:.2f}% ({value['covered']}/{value['total']})" if value else "—"
    rows = ["## GoblinPet host-code coverage", "", f"**Quality gate: {'PASS' if report['passed'] else 'FAIL'}**", "",
            "| Scope | Line coverage | Line minimum | Branch coverage | Branch minimum |",
            "| --- | ---: | ---: | ---: | ---: |"]
    for group in report["groups"]:
        branch_min = f"{group['branch_min']}%" if group['branch_min'] is not None else "—"
        rows.append(f"| {group['name']} | {display(group['lines'])} | {group['line_min']}% | {display(group['branches'])} | {branch_min} |")
    rows.extend(["", f"Per-file line minimums: Python {PYTHON_FILE_MIN}%; C++ {CPP_FILE_MIN}%.", "",
                 "| Source | Lines | Branches |", "| --- | ---: | ---: |"])
    for name, entry in report["files"].items():
        rows.append(f"| `{name}` | {display(entry['lines'])} | {display(entry['branches'])} |")
    if report["failures"]:
        rows.extend(["", "### Failed gates", *[f"- {reason}" for reason in report["failures"]]])
    rows.extend(["", "Scope: deployment/console Python and GCC-instrumented game headers exercised by public host tests. "
                 "Not whole firmware coverage. Private-art-dependent tests, embedded drivers/rendering, hardware behavior, "
                 "compile-only assertions and JavaScript line coverage are not measured. Console JS simulation still runs.",
                 "Detailed missing source lines/branches are in the coverage JSON artifact. No generated firmware, artwork, "
                 "credentials or runtime data are collected.", ""])
    return "\n".join(rows)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--python", type=Path, required=True)
    parser.add_argument("--gcov-dir", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    args.out.mkdir(parents=True, exist_ok=True)
    try:
        report = build_report(root, args.python, args.gcov_dir)
        summary = markdown(report)
    except (OSError, ValueError, KeyError, TypeError) as exc:
        # Fail closed for missing/malformed coverage rather than publishing a pass.
        report = {"schema": 1, "passed": False, "failures": [str(exc)]}
        summary = f"## GoblinPet host-code coverage\n\n**Quality gate: FAIL** — coverage collection incomplete: {exc}\n"
    (args.out / "coverage.json").write_text(json.dumps(report, indent=2) + "\n")
    (args.out / "summary.md").write_text(summary)
    print(summary)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with Path(os.environ["GITHUB_STEP_SUMMARY"]).open("a") as stream:
            stream.write(summary + "\n")
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
