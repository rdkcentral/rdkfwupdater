#!/usr/bin/env python3
"""Plot one or more MemInsight Markdown summaries for comparison."""

import argparse
from dataclasses import dataclass
import html
import math
from pathlib import Path
import re
import sys

from summarize_reports import escape_cell


HEADERS = ["Folder", "Process", "Samples", "PSS min", "PSS max", "PSS average",
           "RSS min", "RSS max", "RSS average"]


@dataclass
class Sample:
    source: int
    folder: str
    process: str
    count: int
    pss: tuple
    rss: tuple


def read_summary(path, source):
    samples = []
    found_header = False
    for number, line in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
        if not line.strip().startswith("|"):
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if "PSS median" in cells or "RSS median" in cells:
            raise ValueError(f"{path}: median summaries are no longer supported; "
                             "regenerate the summary from the original CSV samples")
        if cells == HEADERS:
            found_header = True
            continue
        if not found_header:
            continue
        if all(re.fullmatch(r":?-{3,}:?", cell) for cell in cells):
            continue
        location = f"{path}:{number}"
        if len(cells) != len(HEADERS):
            raise ValueError(f"{location}: expected {len(HEADERS)} table columns")
        try:
            count = int(cells[2])
        except ValueError as error:
            raise ValueError(f"{location}: invalid sample count") from error
        if count == 0 and cells[3:] == ["-"] * 6:
            print(f"WARNING: {location}: skipping folder without samples: {cells[0]}",
                  file=sys.stderr)
            continue
        if count <= 0 or not cells[0] or not cells[1]:
            raise ValueError(f"{location}: folder, process and positive sample count required")
        try:
            values = tuple(float(cell) for cell in cells[3:])
        except ValueError as error:
            raise ValueError(f"{location}: invalid memory value") from error
        if any(not math.isfinite(value) or value < 0 for value in values):
            raise ValueError(f"{location}: memory values must be finite and nonnegative")
        pss, rss = values[:3], values[3:]
        if any(not minimum <= middle <= maximum for minimum, maximum, middle in (pss, rss)):
            raise ValueError(f"{location}: each average must lie between min and max")
        samples.append(Sample(source, html.unescape(cells[0]), html.unescape(cells[1]),
                              count, pss, rss))
    if not found_header:
        raise ValueError(f"{path}: missing MemInsight summary table")
    if not samples:
        raise ValueError(f"{path}: no usable process samples")
    return samples


def plot(samples, paths, output, chart="range"):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.lines import Line2D
    from matplotlib.ticker import ScalarFormatter

    colors = [plt.get_cmap("tab20")(index % 20) for index in range(len(paths))]
    labels = [f"R{sample.source + 1} | {sample.process}\n{sample.folder} "
              f"(n={sample.count})" for sample in samples]
    for metric in ("pss", "rss"):
        figure, axis = plt.subplots(figsize=(13, max(4, len(samples) * 0.6 + 2)))
        try:
            if chart == "bar":
                for index, (label, offset) in enumerate(
                        (("Minimum", -0.24), ("Maximum", 0), ("Average", 0.24))):
                    bars = axis.barh(
                        [position + offset for position in range(len(samples))],
                        [getattr(sample, metric)[index] for sample in samples],
                        height=0.22, label=label)
                    axis.bar_label(bars, fmt="%g", padding=3, fontsize=8)
                axis.margins(x=0.15)
            else:
                for position, sample in enumerate(samples):
                    minimum, maximum, middle = getattr(sample, metric)
                    axis.errorbar(middle, position,
                                  xerr=[[middle - minimum], [maximum - middle]],
                                  fmt="o", capsize=5, color=colors[sample.source])
            axis.set_yticks(range(len(samples)), labels)
            axis.invert_yaxis()
            axis.set_xlim(left=0)
            axis.set_xlabel(f"{metric.upper()} (kB)")
            description = ("minimum, maximum and average" if chart == "bar"
                           else "average and sampled min-max range")
            axis.set_title(f"{metric.upper()} comparison: {description}")
            axis.xaxis.set_major_formatter(ScalarFormatter(useOffset=False))
            axis.grid(axis="x", alpha=0.3)
            axis.set_axisbelow(True)
            if chart == "bar":
                axis.legend(loc="upper left", bbox_to_anchor=(1.02, 1))
            else:
                axis.legend(handles=[
                    Line2D([0], [0], marker="o", color=colors[index],
                           label=f"R{index + 1}: {path.parent.name}/{path.name}")
                    for index, path in enumerate(paths)
                ], loc="upper left", bbox_to_anchor=(1.02, 1))
            figure.tight_layout()
            figure.savefig(output / f"{metric}.png", dpi=150, bbox_inches="tight")
        finally:
            plt.close(figure)


def markdown(samples, paths, chart="range"):
    lines = [
        "# MemInsight Summary Comparison", "",
        ("Memory values are in kB. Bars show sampled minimum, maximum and arithmetic "
         "average. Sampled maxima are not guaranteed lifetime peaks." if chart == "bar"
         else "Memory values are in kB. Dots show averages; whiskers show sampled minimum "
         "and maximum, not confidence intervals or guaranteed lifetime peaks."),
        "Rows are preserved separately; folders/processes are not assumed to represent "
        "equivalent workloads across reports.", "",
        "## Input reports", "",
    ]
    for index, path in enumerate(paths):
        lines.append(f"- **R{index + 1}**: "
                     f"{escape_cell(path.parent.name + '/' + path.name)}")
    lines.extend([
        "", "## PSS", "", "![PSS comparison](./pss.png)",
        "", "## RSS", "", "![RSS comparison](./rss.png)",
        "", "## Statistics", "",
        "| Report | " + " | ".join(HEADERS) + " |",
        "| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ])
    for sample in samples:
        cells = [f"R{sample.source + 1}", escape_cell(sample.folder),
                 escape_cell(sample.process), str(sample.count)]
        cells.extend(str(int(value)) if value.is_integer() else str(value)
                     for value in sample.pss + sample.rss)
        lines.append("| " + " | ".join(cells) + " |")
    return "\n".join(lines) + "\n"


def compare(paths, output, chart="range"):
    samples = []
    for index, path in enumerate(paths):
        samples.extend(read_summary(path, index))
    if not samples:
        raise ValueError("Provide at least one summary file")
    output.mkdir(parents=True, exist_ok=True)
    plot(samples, paths, output, chart=chart)
    (output / "comparison.md").write_text(markdown(samples, paths, chart=chart), encoding="utf-8")


def main(chart="range"):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("summaries", type=Path, nargs="+",
                        help="One or more summary.md files, in display order")
    default_output = "comparision_bar" if chart == "bar" else "comparision"
    parser.add_argument("-o", "--output", type=Path, default=Path(default_output),
                        help=f"Output directory (default: ./{default_output})")
    arguments = parser.parse_args()
    try:
        compare(arguments.summaries, arguments.output, chart=chart)
    except ImportError as error:
        print(f"ERROR: {error}. Install plotting dependencies with: "
              "python3 -m pip install matplotlib", file=sys.stderr)
        return 1
    except (OSError, ValueError) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        return 1
    print(f"Charts and Markdown written to {arguments.output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
