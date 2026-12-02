# RDKFW-003 filename and destination truncation tests

Build the current PR branch in the configured Linux VM. No build or test results are implied by this plan.

## L1 focused unit tests

From the unit-test build directory:

```sh
./rdkfw_main_gtest --gtest_filter='XconfFilenameSecurityTest.*:XconfResponseSecurityTest.*:DirectCDNParsingTest.RejectsTruncated*:DirectCDNOrchestratorTest.RejectsArtifactDestinationsTooLongForDownloaderPathname:checkTriggerUpgradeTest.PDRISuffixExactFitAndOverflowBoundaries'
./rdkfw_main_gtest --gtest_filter='XconfFilenameSecurityTest.LegacyPciPathTooLongForDownloaderIsRejectedBeforeTransfer'
./rdkfwupdatemgr_main_flow_gtest --gtest_filter='RdkFwupdateMgrMainFlowTest.XconfUnsafeFilenameRejectedBeforeUpgrade:RdkFwupdateMgrMainFlowTest.CheckTriggerUpgrade_RejectsDestinationBeyondDownloaderPathCapacity:RdkFwupdateMgrMainFlowTest.PDRISuffixExactFitAndOverflowBoundaries'
```

Expected checks:

- Raw JSON PCI filename at/over `cloudFWFile` capacity is rejected.
- Raw JSON PDRI filename at/over `cloudPDRIVersion` capacity is rejected.
- Raw JSON legacy peripheral list and Direct CDN peripheral filename at/over `peripheralFirmwares` capacity are rejected.
- Legacy peripheral lists of 255 bytes are rejected before the CLI/daemon append their comma; a 254-byte list can append comma plus NUL exactly within the 256-byte response field.
- Oversized values fail before the parser emits peripheral telemetry.
- The CLI and daemon reject otherwise-valid PCI names when the final path would not fit `FileDwnl_t.pathname` (128 bytes).
- Direct CDN PCI and peripheral artifacts also fail before either downloader is called when the final path cannot fit.

PDRI filenames have a smaller response field than the pathname field, so the complete configured-directory-plus-PDRI path cannot reach the 128-byte pathname limit with current field sizes. The runtime PDRI path check remains necessary to enforce the contract and protect future field-size changes; test PDRI name extraction truncation and the `.bin` suffix-capacity guard.

The legacy PDRI suffix guard has an exact boundary test in both binaries: a 59-byte model-matching basename can append `.bin` and NUL into the 64-byte field; lengths 60 through 63 must return `-1`, preserve the original name, and make no upgrade/download request. The accepted CLI case asserts the downloader receives the full suffixed path; the daemon case observes the upgrade-request callback.

## L2 MockXConf scenarios

Use a disposable VM with mock XConf. Start from a valid, eligible baseline response. Change one value at a time:

1. `firmwareFilename` exactly at the JSON destination capacity and one byte beyond.
2. `additionalFwVerInfo` exactly at capacity and one byte beyond, with a valid PCI filename.
3. Legacy `remCtrl*` value list at capacity and beyond.
	- Specifically test 254 characters (delimiter fits) and 255 characters (reject before caller appends delimiter).
4. Direct CDN `remCtrl` product value at capacity and beyond, with a valid product URL.
5. A valid basename whose configured directory plus basename reaches/exceeds the 128-byte download pathname limit.
6. A valid control response after each negative case.

For every rejected case require: parser/upgrade failure, no artifact GET, no flash invocation, no cleanup/removal, no RDM invocation, no URL/catalogue state-file change, and unchanged outside canary. For controls require the expected artifact GET and normal processing. Do not rely on process exit status alone; the CLI rejection status is covered by the caller-level L1 test.

No existing MockXConf endpoint is assumed to emit these oversized fields. Create disposable response fixtures in the VM; do not alter production XConf and do not send malicious responses to a device.

## Device sanity

On target hardware use only approved normal XConf responses and firmware. Check normal legacy PCI/PDRI flows, Direct CDN per-artifact flow where enabled, and daemon CheckForUpdate behavior. Confirm ordinary production filenames are accepted, requests reach the expected endpoint, and the normal update/status path completes. Do not use overlong or traversal payloads on a production device.

Capture tested commit and image, exact test names/counts, raw MockXConf response, POST/GET logs, destination path, sentinel hashes before/after, no-flash/no-RDM evidence, and cleanup. A general green L2 suite is not proof of these boundary cases unless these scenarios were explicitly run.
