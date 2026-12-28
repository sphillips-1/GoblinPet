"""Unit-test the coverage quality gate itself, independent of coverage tools."""
import gzip
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location("report_coverage", Path(__file__).with_name("report-coverage.py"))
reporter = importlib.util.module_from_spec(spec)
spec.loader.exec_module(reporter)


class GateTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.py = self.root / "python.json"
        self.gcov = self.root / "gcov"
        self.gcov.mkdir()
        self.data = {"meta": {"branch_coverage": True}, "files": {}}
        for _, _, names in reporter.PYTHON_GROUPS.values():
            for name in names:
                self.data["files"][name] = {"summary": {"covered_lines": 100, "num_statements": 100,
                                            "covered_branches": 100, "num_branches": 100},
                                            "missing_lines": [], "missing_branches": []}
        self.write_gcov("first", reporter.CPP_REQUIRED)

    def write_gcov(self, name, sources, covered=True):
        data = {"current_working_directory": str(self.root), "files": [
            {"file": source, "lines": [{"line_number": i, "count": 1 if covered else 0} for i in range(1, 11)]}
            for source in sources]}
        with gzip.open(self.gcov / (name + ".gcov.json.gz"), "wt") as out:
            json.dump(data, out)

    def report(self):
        self.py.write_text(json.dumps(self.data))
        return reporter.build_report(self.root, self.py, self.gcov)

    def test_all_pass_and_duplicate_header_not_double_counted(self):
        self.write_gcov("second", ("tests/../" + reporter.CPP_REQUIRED[0],), covered=False)
        r = self.report()
        self.assertTrue(r["passed"])
        self.assertEqual(r["groups"][-1]["lines"]["total"], 10 * len(reporter.CPP_REQUIRED))
        self.assertEqual(r["files"][reporter.CPP_REQUIRED[0]]["lines"]["percent"], 100)

    def test_group_and_per_file_thresholds_fail(self):
        name = reporter.PYTHON_GROUPS["Deployment Python"][2][0]
        self.data["files"][name]["summary"].update(covered_lines=50, covered_branches=10)
        r = self.report()
        self.assertFalse(r["passed"])
        self.assertTrue(any(name in reason for reason in r["failures"]))
        self.assertTrue(any("Deployment Python branches" in reason for reason in r["failures"]))
        self.assertIn("Quality gate: FAIL", reporter.markdown(r))

    def test_cpp_low_file_cannot_hide_in_aggregate(self):
        self.write_gcov("first", reporter.CPP_REQUIRED[1:])
        self.write_gcov("bad", reporter.CPP_REQUIRED[:1], covered=False)
        r = self.report()
        self.assertFalse(r["passed"])
        self.assertTrue(any(reporter.CPP_REQUIRED[0] in reason for reason in r["failures"]))

    def test_new_untested_deployment_module_is_not_silently_ignored(self):
        source = self.root / "scripts/goblin-lcd2/new_module.py"
        source.parent.mkdir(parents=True)
        source.write_text("def new_code(): return 1\n")
        with self.assertRaisesRegex(ValueError, "new_module.py"):
            self.report()

    def test_missing_coverage_fails_closed(self):
        self.write_gcov("first", reporter.CPP_REQUIRED[1:])
        with self.assertRaisesRegex(ValueError, r"Missing C\+\+ header"):
            self.report()
        name = reporter.PYTHON_GROUPS["Deployment Python"][2][0]
        del self.data["files"][name]
        with self.assertRaisesRegex(ValueError, "Missing Python source"):
            self.report()


if __name__ == "__main__":
    unittest.main()
