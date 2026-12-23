# Changelog

All notable changes are listed here. The versions follow
[Semantic Versioning](https://semver.org/).

## [2.1.1] - 2026-12-24

### Added

- Test of an offset behind the end of a block in the receive ring, the condition that did not have
  MC/DC, and tests of the three counters at their largest value.
- `tools/check_mcdc.py` and the CI job `mcdc`: MC/DC with GCC 14, open decisions in
  `docs/COVERAGE_RECORD.md`.

### Changed

- Terms for contributions in `CONTRIBUTING.md`: norxs may also pass contributions on under other
  terms, including those of a commercial license.
- `NOTICE`: trademarks, and the rights of others that the license does not cover.
- The release workflow can also be started by hand; it then creates the tag of the version.

## [2.0.0] - 2026-12-22

The interfaces and the behaviour have changed.

### Security

- `RxRing` reads frames from a TPACKET_V3 ring. A test in CI runs the whole agent on virtual
  interfaces.
- In-line mode (`--inline`): accepted frames are forwarded between two interfaces, all others are
  held back. On a mirror port the agent only records.
- `EthernetDecoder` finds SOME/IP behind VLAN tags, IPv4 options and IPv6 extension headers. Every
  message of a datagram is inspected.
- Fragments, TCP and IPv6 on a SOME/IP port, truncated and malformed frames are violations.
- Restricted methods need the address of the client in addition to its ID; responses have to come
  from the server.
- `E2eProfile4` implements AUTOSAR E2E Profile 4 and checks torque requests.
- Repeated violations share a record and one summary per second.
- The process gives up all capabilities before the first frame.

### Added

- `FrameInspector`: the decision about a frame as a portable library without Linux.
- Unit for systemd with a user of its own and restricted rights.
- Options `--cpu`, `--priority` and `--verbose`.
- Count of frames that were lost in the receive ring or during transmission.
- 60 tests, fuzzing in CI, benchmark from the Ethernet header to the verdict.
- CI with GCC and Clang, CodeQL and clang-tidy. Actions are pinned to a commit.
- Releases with source archive, bill of materials, checksums and an attestation of origin.
- SPDX license identifier in every source file, checked in CI.

### Changed

- The agent waits in `poll()` while there is no traffic, and continues when an interface returns.
- The limit for torque requests is 1,100 per second; the example requests 1,000.
- Threat and hazard analysis revised; ASIL according to ISO 26262-3, Table 4.

### Fixed

- The E2E counter wraps from 0xFFFF to 0.
- A missing GoogleTest is reported by the build.

### Removed

- `E2EProtection`, replaced by `E2eProfile4`.

## Withdrawn versions

Versions 1.0.0 and 1.1.0 (June 2026) contain defects in safety and security functions and must not
be used.
