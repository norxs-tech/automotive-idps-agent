# Changelog

The versions follow [Semantic Versioning](https://semver.org/).

## [2.1.4] - 2026-12-28

This release replaces all earlier ones.

- Inspection of the SOME/IP messages in a vehicle network: permitted senders, rate limits, E2E
  Profile 4 and service discovery.
- Two modes: in line between two interfaces, where a frame that violates the policy is not forwarded,
  and monitoring, for example on the mirror port of a switch.
- The part that decides about a frame is a library that uses no function of the operating system.
- Records with a limited number of log messages, and a count of the frames that the kernel has discarded.
- A systemd unit with a user of its own, without capabilities after the start.
- 65 unit tests on x86_64 and aarch64, MC/DC for 81 of 81 conditions in decisions with several conditions,
  a test of the whole agent on virtual interfaces, and fuzzing from the Ethernet header to the verdict.
- Source archive, SPDX bill of materials, results of the tests, SHA-256 checksums, and signed
  attestations of the origin and of the tests.

## Earlier versions

Versions before 2.1.4 are withdrawn and must not be used: some of them contain defects in safety and
security functions.
