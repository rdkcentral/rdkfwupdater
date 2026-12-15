# MemInsight Summary Comparison

Memory values are in kB. Bars show sampled minimum, maximum and arithmetic average. Sampled maxima are not guaranteed lifetime peaks.
Rows are preserved separately; folders/processes are not assumed to represent equivalent workloads across reports.

## Input reports

- **R1**: /meminsight-summary.md
- **R2**: /meminsight-summary-up.md

## PSS

![PSS comparison](./pss.png)

## RSS

![RSS comparison](./rss.png)

## Statistics

| Report | Folder | Process | Samples | PSS min | PSS max | PSS average | RSS min | RSS max | RSS average |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| R1 | 24977-meminsight-Wxqp8M | rdkvfwupgrader | 65 | 6490 | 7903 | 7881.261538461538 | 9288 | 11984 | 11942.523076923077 |
| R1 | 24978-meminsight-Wxqp8M | rdkvfwupgrader | 65 | 79 | 7903 | 7760.892307692307 | 11 | 11984 | 11758.323076923078 |
| R2 | 24977-meminsight-Wxqp8M | rdkvfwupgrader | 65 | 6490 | 7903 | 7881.261538461538 | 9288 | 11984 | 11942.523076923077 |
| R2 | 24978-meminsight-Wxqp8M | rdkvfwupgrader | 65 | 69 | 7901 | 7760.892307692307 | 11 | 11984 | 11758.323076923078 |
