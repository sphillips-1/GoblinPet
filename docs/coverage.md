# Host-code coverage and PR quality gate

The host-only [save migration](save-migration.md) contract, [Chieftain training/mentoring/combat engine, activation gate, growth curve and cosmetic milestone selection](epic-1-chieftain.md), danger handoff logic, and [OTA elapsed checkpoint](deployment.md) are included in the required C++ scope.

Every PR to `main` runs `scripts/validate-cloud.sh --coverage "$RUNNER_TEMP/goblin-coverage"` in the existing **GoblinPet PR checks / checks** job. It uses pinned coverage.py for Python and the same GCC/gcov toolchain for public C++ host tests. A failed test, failed collection, missing expected source coverage, or below-threshold coverage fails the check. Reports appear in the Actions job summary and the `goblinpet-host-coverage` artifact (14 days): `summary.md` and machine-readable `coverage.json`, including per-file uncovered lines and Python branches. Only source metrics are uploaded, not raw coverage databases, binaries, private artwork, secrets, or device data. No M920 runner/device is used.

## Initial quality floors (Epic 0)

| Scope | Minimum lines | Minimum branches | Initial cloud baseline |
| --- | ---: | ---: | --- |
| Deployment Python | 85% | 65% | 91.13% lines; 70.59% branches |
| King deployment Python | 85% | 65% | New scope |
| Console Python | 80% | 75% | 85.07% lines; 84.78% branches |
| C++ host logic | 90% | not gated | 94.59% lines |

In addition, each measured Python module must have at least 80% line coverage and each measured C++ header at least 65% (existing `camp_life.h` is at 70.37%). Threshold comparisons use unrounded counts; aggregate results are weighted by executable lines/branches, not averaged percentages. The group floors prevent highly covered game logic from masking weak deployment or console code, and the individual floors prevent high-coverage files from masking a neglected module. These are pragmatic initial floors with modest headroom, not a claim of complete testing or a ceiling. Raise them through reviewed PRs as coverage grows; do not lower them merely to pass a failing change. No changed-line percentage or compiler-dependent C++ branch gate is imposed yet.

## Scope and limitations

Epic 3 adds required host coverage for collective warband projections,
recruitment and tribal combat state. The tribal session regression exercises
save migration and recovery. Camp, warband combat and tribal scanline
fixtures also run on every PR. As with the existing combat renderer
regressions, they compile without coverage instrumentation so display-only
art dependencies do not enter the gameplay coverage metric. Synthetic
scanline tests do not establish physical LCD acceptance.

King rescue recruitment is measured by a King-profile host regression.
It exercises checkpoint recovery, save migration, failed writes and promotion.

Epic 2.4 adds the shared camp scene's role mapping, motion, hit testing and
scanline painting to the required C++ scope. Native preview fixtures exercise
the same renderer with synthetic sprites. Optional private-art previews remain
outside Git and do not establish physical LCD acceptance.

- Python: all non-test `.py` under `scripts/goblin-lcd2/` and `scripts/goblin-king/` plus `firmware/cyd/lcd_console.py` and `art_pack.py`. Each deployment subtree has its own quality floor. An added production deployment module is required in the coverage data even if tests never import it. Coverage.py measures executable statements and branch outcomes, not source line counts. Other firmware baking helpers are out of scope until associated host tests are added.
- C++: unique instrumented source lines under `firmware/cyd/include/` from public host test executables. Compile at `-O0 --coverage -fkeep-inline-functions` to include uncalled inline functions. JSON data from each test are merged by normalized source path and line number (count a line once, covered if any test executes it). Required headers are listed in `scripts/report-coverage.py`; dropping their tests or coverage data fails closed. As new testable logic is introduced, add a host test to `validate-cloud.sh` and its header to the required scope. A source file not linked/compiled by any host test is **not** represented by these percentages.
- The combat, Chief panel and shared accessory renderer are exercised at native 320×240 with original fixture sprites, including bounds, foreground visibility, eyes/silhouette, multiple scales, touch rectangle alignment, health bars and changing frames. Equipment tier derivation is included in the required measured scope; embedded renderer is not. Synthetic blank animation-format data tests parser validity and allocation/error behavior, not the actual visual assets. Embedded board code, drivers, display timing, private-art-dependent tests, actual OTA, running firmware version and saves are not proven by these reports. Compile-time clock checks and the JS console simulation still execute but do not claim executable line coverage. JavaScript line coverage is not measured yet.
- The 2026-12-27 baseline used GCC 14 and coverage.py 7.10.7 in the cloud scratch runner; GCC versions can vary in their instrumented line mappings. Check the actual GitHub job summary too.

## Local use

```bash
python3 -m venv /tmp/goblin-coverage-venv
/tmp/goblin-coverage-venv/bin/python -m pip install -r scripts/requirements-coverage.txt
PATH="/tmp/goblin-coverage-venv/bin:$PATH" bash scripts/validate-cloud.sh --coverage /tmp/goblin-coverage
```

Plain `bash scripts/validate-cloud.sh` continues to run all tests without requiring the coverage dependency. The five synthetic policy tests exercise low-coverage rejection, scope omissions and duplicate header accounting. The coverage-enabled PR command is the authoritative quality check.

## Merge protection

A below-floor result exits nonzero from the existing `checks` job, not a warning. Repository administrators should require the **checks** status check on `main` via branch protection/rulesets (select the actual check in GitHub Settings rather than creating another workflow). The PR deliberately does not change repository administration or live deployment settings; verify that the existing status check is required before merging. No firmware deployment can occur from this PR check.
