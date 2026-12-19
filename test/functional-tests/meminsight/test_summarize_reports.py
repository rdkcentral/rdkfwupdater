import contextlib
import io
from pathlib import Path
import tempfile
import unittest

from summarize_reports import summarize


class SummaryTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)

    def report(self, folder, filename, rows):
        directory = self.root / folder
        directory.mkdir(parents=True, exist_ok=True)
        (directory / filename).write_text(
            "RUN_ID,REPORT_VERSION\nexample,1.4.0\n\n"
            "MemTotal,MemFree\n100000,50000\n\nProcesses:\n"
            "PID,EXE,RSS,PSS,SHARED_CLEAN,PRIVATE_CLEAN,PRIVATE_DIRTY,"
            "SWAP_PSS,MIN_FAULTS,MAJ_FAULTS,CPU_TIME\n" + rows,
            encoding="utf-8")

    def test_statistics_group_folders_and_processes_and_exclude_total(self):
        self.report("run-a", "one.csv",
                    "12,updater,100,30,0,0,0,0,0,0,0\n"
                    "13,daemon,0,0,0,0,0,0,0,0,0\n"
                    "0,Total,9999,9999,0,0,0,0,0,0,0\n")
        self.report("run-a", "two.csv", "12,updater,202,52,0,0,0,0,0,0,0\n")
        self.report("run-b", "one.csv", "20,updater,900,800,0,0,0,0,0,0,0\n")
        result = summarize(self.root)
        self.assertIn("| run-a | updater | 2 | 30 | 52 | 41.00 | 100 | 202 | 151.00 |", result)
        self.assertIn("| run-a | daemon | 1 | 0 | 0 | 0.00 | 0 | 0 | 0.00 |", result)
        self.assertIn("| run-b | updater | 1 | 800 | 800 | 800.00 | 900 | 900 | 900.00 |", result)
        self.assertNotIn("9999", result)

    def test_nested_samples_and_empty_folder_are_explicit(self):
        self.report("run/sample-meminsight", "one.csv",
                    "12,process|name,120,60,0,0,0,0,0,0,0\n")
        (self.root / "empty").mkdir()
        warnings = io.StringIO()
        with contextlib.redirect_stderr(warnings):
            result = summarize(self.root)
        self.assertIn("| run | process&#124;name | 1 |", result)
        self.assertIn("| empty | (no process samples) | 0 |", result)
        self.assertIn("WARNING:", warnings.getvalue())

    def test_average_uses_every_sample_not_the_middle_value(self):
        for index, (rss, pss) in enumerate(((0, 0), (31, 11), (240, 80))):
            self.report("run", f"{index}.csv",
                        f"12,updater,{rss},{pss},0,0,0,0,0,0,0\n")
        result = summarize(self.root)
        self.assertIn("PSS average", result)
        self.assertIn("RSS average", result)
        self.assertNotIn("median", result)
        self.assertIn("| run | updater | 3 | 0 | 80 | 30.33 | 0 | 240 | 90.33 |", result)

    def test_invalid_csv_and_missing_directory_fail_explicitly(self):
        with self.assertRaisesRegex(ValueError, "does not exist"):
            summarize(self.root / "missing")
        self.report("run", "bad.csv", "12,updater,invalid,40,0,0,0,0,0,0,0\n")
        with self.assertRaisesRegex(ValueError, "invalid PID, RSS or PSS"):
            summarize(self.root)
        (self.root / "run" / "bad.csv").write_text("unrelated,data\n")
        with self.assertRaisesRegex(ValueError, "missing MemInsight process header"):
            summarize(self.root)


if __name__ == "__main__":
    unittest.main()
