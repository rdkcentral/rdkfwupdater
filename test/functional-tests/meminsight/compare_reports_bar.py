#!/usr/bin/env python3
"""Generate grouped PSS/RSS bar charts from MemInsight Markdown summaries."""

import sys

from compare_reports import main


if __name__ == "__main__":
    sys.exit(main(chart="bar"))
