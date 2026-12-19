#!/usr/bin/env python3
"""Summarize MemInsight process CSV samples as a Markdown table."""

import argparse
import csv
from pathlib import Path
from statistics import mean
import sys


def read_processes(path):
    with path.open(newline="", encoding="utf-8-sig") as stream:
        reader = csv.reader(stream)
        header = None
        for row in reader:
            if not row or not any(field.strip() for field in row):
                continue
            if row[:4] == ["PID", "EXE", "RSS", "PSS"]:
                header = row
                continue
            if header is None:
                continue
            location = f"{path}:{reader.line_num}"
            if len(row) != len(header):
                raise ValueError(f"{location}: incomplete process row")
            try:
                pid = int(row[0])
                rss, pss = int(row[2]), int(row[3])
            except ValueError as error:
                raise ValueError(f"{location}: invalid PID, RSS or PSS") from error
            if pid < 0 or rss < 0 or pss < 0:
                raise ValueError(f"{location}: negative PID, RSS or PSS")
            if pid == 0:
                continue
            if not row[1].strip():
                raise ValueError(f"{location}: missing process name")
            yield row[1], rss, pss
        if header is None:
            raise ValueError(f"{path}: missing MemInsight process header")


def escape_cell(value):
    return value.replace("&", "&amp;").replace("<", "&lt;").replace(
        ">", "&gt;").replace("|", "&#124;").replace("\r", " ").replace("\n", " ")


def summarize(root):
    if not root.is_dir():
        raise ValueError(f"Report directory does not exist: {root}")
    folders = sorted(path for path in root.iterdir() if path.is_dir())
    if not folders:
        raise ValueError(f"No report folders found in {root}")
    lines = [
        "# MemInsight Memory Summary",
        "",
        "All memory values are in kB. Statistics use collected process rows, "
        "not system totals. Samples with the same process name are combined within each folder.",
        "",
        "| Folder | Process | Samples | PSS min | PSS max | PSS average | "
        "RSS min | RSS max | RSS average |",
        "| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for folder in folders:
        processes = {}
        for path in sorted(folder.rglob("*.csv")):
            for name, rss, pss in read_processes(path):
                samples = processes.setdefault(name, {"rss": [], "pss": []})
                samples["rss"].append(rss)
                samples["pss"].append(pss)
        if not processes:
            print(f"WARNING: No process samples found in {folder}", file=sys.stderr)
            lines.append(f"| {escape_cell(folder.name)} | (no process samples) | 0 | "
                         "- | - | - | - | - | - |")
        for name, samples in sorted(processes.items()):
            rss, pss = samples["rss"], samples["pss"]
            values = [
                min(pss), max(pss), f"{mean(pss):.2f}",
                min(rss), max(rss), f"{mean(rss):.2f}",
            ]
            cells = [escape_cell(folder.name), escape_cell(name), str(len(rss))]
            cells.extend(str(value) for value in values)
            lines.append("| " + " | ".join(cells) + " |")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", nargs="?", type=Path,
                        default=Path("/tmp/meminsight-reports"),
                        help="Parent of process report folders (default: /tmp/meminsight-reports)")
    parser.add_argument("-o", "--output", type=Path,
                        help="Output Markdown path (default: DIRECTORY/summary.md)")
    arguments = parser.parse_args()
    output = arguments.output or arguments.directory / "summary.md"
    try:
        report = summarize(arguments.directory)
        output.write_text(report, encoding="utf-8")
    except (OSError, ValueError, csv.Error) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        return 1
    print(f"Report written to {output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
