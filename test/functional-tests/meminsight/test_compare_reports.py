import contextlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from compare_reports import compare, markdown, read_summary


class ComparisonTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)

    def summary(self, name, rows):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(
            "# MemInsight Memory Summary\n\n"
            "| Folder | Process | Samples | PSS min | PSS max | PSS average | "
            "RSS min | RSS max | RSS average |\n"
            "| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n" +
            rows, encoding="utf-8")
        return path

    def test_three_reports_preserve_all_rows_and_render_real_images(self):
        paths = [
            self.summary("release-a/summary.md",
                         "| a | updater | 2 | 10 | 20 | 15.5 | 30 | 50 | 40 |\n"
                         "| b | daemon | 1 | 0 | 0 | 0 | 0 | 0 | 0 |\n"),
            self.summary("release-b/summary.md",
                         "| c | updater | 3 | 12 | 22 | 18 | 35 | 60 | 45 |\n"),
            self.summary("release-c/summary.md",
                         "| d | other&#124;process | 1 | 15 | 15 | 15 | 40 | 40 | 40 |\n"),
        ]
        output = self.root / "comparision"
        compare(paths, output)
        report = (output / "comparison.md").read_text()
        for label in ("R1", "R2", "R3"):
            self.assertIn(f"**{label}**", report)
        self.assertIn("| R1 | a | updater | 2 | 10 | 20 | 15.5 |", report)
        self.assertIn("PSS average", report)
        self.assertIn("RSS average", report)
        self.assertIn("Dots show averages", report)
        self.assertIn("| R3 | d | other&#124;process |", report)
        for metric in ("pss", "rss"):
            self.assertIn(f"](./{metric}.png)", report)
            import matplotlib.image as image
            pixels = image.imread(output / f"{metric}.png")
            self.assertGreater(pixels.shape[0], 100)
            self.assertGreater(pixels.shape[1], 100)
        import matplotlib.pyplot as plt
        self.assertEqual(plt.get_fignums(), [])

    def test_single_report_and_empty_rows(self):
        path = self.summary("one.md",
                            "| empty | (no process samples) | 0 | - | - | - | - | - | - |\n"
                            "| a | updater | 1 | 1 | 1 | 1 | 2 | 2 | 2 |\n")
        warnings = io.StringIO()
        with contextlib.redirect_stderr(warnings):
            samples = read_summary(path, 0)
        self.assertEqual(len(samples), 1)
        self.assertIn("WARNING:", warnings.getvalue())
        self.assertIn("| R1 | a | updater |", markdown(samples, [path]))

    def test_bar_charts_use_min_max_average_for_every_report(self):
        paths = [
            self.summary(f"release-{index}/summary.md",
                         "| a | updater | 3 | 10 | 30 | 20 | 40 | 80 | 60 |\n")
            for index in range(3)
        ]
        import matplotlib
        matplotlib.use("Agg")
        from matplotlib.figure import Figure
        savefig = Figure.savefig
        widths = []

        def capture(figure, *args, **kwargs):
            widths.append([bar.get_width() for bar in figure.axes[0].patches])
            savefig(figure, *args, **kwargs)

        output = self.root / "comparision_bar"
        with patch.object(Figure, "savefig", capture):
            compare(paths, output, chart="bar")
        self.assertEqual(widths, [
            [10] * 3 + [30] * 3 + [20] * 3,
            [40] * 3 + [80] * 3 + [60] * 3,
        ])
        report = (output / "comparison.md").read_text()
        self.assertIn("Bars show sampled minimum, maximum and arithmetic average", report)
        self.assertNotIn("Dots", report)
        self.assertIn("| R3 |", report)
        for metric in ("pss", "rss"):
            self.assertTrue((output / f"{metric}.png").is_file())

    def test_invalid_input_does_not_generate_output(self):
        for values in ("10 | 20 | 21 | 30 | 50 | 40",
                       "nan | 20 | 15 | 30 | 50 | 40",
                       "-1 | 20 | 15 | 30 | 50 | 40"):
            with self.subTest(values=values):
                path = self.summary("invalid.md", f"| a | updater | 1 | {values} |\n")
                with patch("compare_reports.plot") as plot:
                    with self.assertRaises(ValueError):
                        compare([path], self.root / "output")
                    plot.assert_not_called()
        path.write_text("no table\n")
        with self.assertRaisesRegex(ValueError, "missing"):
            read_summary(path, 0)
        path.write_text("| Folder | Process | Samples | PSS median | RSS median |\n")
        with self.assertRaisesRegex(ValueError, "regenerate"):
            read_summary(path, 0)
        path = self.summary("empty.md",
                            "| empty | (no process samples) | 0 | - | - | - | - | - | - |\n")
        with contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaisesRegex(ValueError, "no usable"):
                read_summary(path, 0)


if __name__ == "__main__":
    unittest.main()
