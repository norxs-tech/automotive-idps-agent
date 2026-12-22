# Changelog

All notable changes to the **norxs automotive-idps-agent** are documented here.
This project follows [Semantic Versioning](https://semver.org/).

---

## [2.0.0] — 2026-12-22

The interfaces and the behaviour have changed. Please update: version 1.x did not protect a
network, see below.

### Security

- **The agent never received a frame.** The capture loop read the version field of a
  TPACKET_V3 block in place of its status. `RxRing` replaces it. A test on virtual
  interfaces now runs the whole agent in CI.
- **Attack frames were not dropped.** The agent received copies of the frames and counted
  a "drop", while the frame had already reached its receiver. The new in-line mode forwards
  accepted frames between two interfaces and holds back the others. Monitoring is
  described as what it is.
- The Ethernet header was read as a SOME/IP header. `EthernetDecoder` finds the messages
  behind VLAN tags, IPv4 options and IPv6 extension headers.
- Only the first frame of a block and the first message of a datagram were inspected. A
  message behind an accepted one is now evaluated, and every byte has to belong to a message.
- IP fragments, TCP and IPv6 on a SOME/IP port, truncated and malformed frames went
  unnoticed. They are violations now and are reported.
- The client ID was the only proof of the sender. Restricted methods now need the address
  of the client too, and responses have to come from the server. `Inverter::TorqueRequest`
  is a restricted method as well.
- Foreign requests used up the number of permitted torque requests, so that those of the
  real sender were refused.
- The E2E check used a format of its own under the name "Profile 5" and was not connected to
  the rules. `E2eProfile4` implements AUTOSAR E2E Profile 4 and checks torque requests.
- A flood of one kind of violation displaced all other records and wrote one line per frame.
  Repeated violations now share a record and one summary per second.
- The process kept its privileges. It gives up all capabilities before the first frame.
- The socket received frames of all interfaces before it was bound.

### Added

- In-line mode (`--inline`), including the VLAN tag that the network interface removes
- `FrameInspector`: the decision about a frame as a portable library without Linux
- Unit for systemd with a user of its own and restricted rights
- Options `--cpu`, `--priority` and `--verbose`; errors of these settings end the start
- Count and report of frames that were lost in the receive ring or during transmission
- Test on virtual interfaces in network namespaces, fuzzing in CI, benchmark from the
  Ethernet header to the verdict
- CI with GCC and Clang, CodeQL, clang-tidy, actions pinned to a commit, Dependabot
- A tag creates a release with source archive, bill of materials, checksums and an attestation of
  their origin (`.github/workflows/release.yml`).
- Every source file states its license with an SPDX identifier; CI checks it.

### Fixed

- The agent used a full processor while there was no traffic. It now waits in `poll()`.
- An interface that goes down and comes back no longer stops the reception.
- The limit for torque requests was equal to the nominal rate, so that correct requests were
  refused at the border of a window. It is 1,100 per second now.
- The E2E counter could not wrap from 0xFFFF to 0.
- The tests were left out without a message when GoogleTest was missing.

### Changed

- 60 tests in place of 35
- Threat and hazard analysis revised. The ASIL of the torque hazards is C and that of the
  service discovery hazard is A, as the table of ISO 26262-3 gives them for the chosen
  classes; the two documents contradicted each other before.
- References to clauses of ISO 26262, ISO/SAE 21434, UN R155 and MISRA that were not right
  have been removed. Clause numbers of ISO/IEC 5230 and ISO/IEC 18974 corrected.
- Latency figures removed: they came from another processor than the one they were given
  for, and did not include the decoding of the frame.

### Removed

- `E2EProtection` (replaced by `E2eProfile4`)

---

## [1.1.0] — 2026-06-11

### Added — Supply-Chain & Organizational Compliance

- **`SECURITY.md`** — coordinated vulnerability disclosure policy per ISO/IEC 18974
  and ISO/IEC 29147/30111: reporting channels, CVD SLA (ack ≤ 3 days, critical fix
  ≤ 30 days), supported-versions matrix, CVSS v3.1 triage process
- **`NOTICE`** — complete third-party attribution inventory (ISO/IEC 5230 §3.3.2);
  documents that the shipped runtime contains zero vendored third-party source
- **`sbom/automotive-idps-agent.spdx.json`** — SPDX 2.3 Software Bill of Materials
  covering the root package and all test-only dependencies (GoogleTest, libFuzzer),
  with PURL/CPE security references and NTIA minimum elements
- **`docs/OPENCHAIN_COMPLIANCE.md`** — clause-by-clause OpenChain ISO/IEC 5230 and
  ISO/IEC 18974 program evidence mapping
- **`docs/NIST_CSF_Mapping.md`** — NIST CSF 2.0 mapping of product capabilities and
  repository practices across all six functions (GV / ID / PR / DE / RS / RC)
- **SPDX-License-Identifier tags** (`LicenseRef-norxs-RI-1.0`) added to every source,
  test, and build file — REUSE-style machine-readable licensing

### Added — CI Pipeline (5 → 7 jobs)

- **Job 6 — Supply Chain (SBOM & SPDX):** SPDX 2.3 schema/field validation, per-file
  SPDX tag enforcement, compliance-artifact completeness check, SBOM↔CMake version sync
- **Job 7 — Dependency Review (PRs):** GitHub dependency-review gate failing on any
  known vulnerability (ISO/IEC 18974 §3.3.1)

### Added — Test Suite (29 → 35 cases)

- `SomeIpDissector.AllDefinedMsgTypesDecodeCorrectly` — full branch coverage of the
  10-value message-type whitelist
- `SomeIpDissector.LengthFieldBelowMinimumReturnsNotOk` — wire length < 8 guard
- `SomeIpDissector.LengthFieldAboveSanityBoundReturnsNotOk` — integer-overflow guard
- `SomeIpDissector.PayloadPointerAliasesCallerBuffer` — zero-copy contract verification
- `E2EProtection.CheckOversizedPayloadReturnsInputTooLong` — WCET bound guard
- `E2EProtection.CounterRolloverIsRejected` — 0xFFFF→0x0000 replay defence, with
  state-non-advancement assertion
- Unit-tested core library now at **100% line / 100% function coverage**
  (was 93.9% / 100%)

### Changed

- CI Job 1 coverage gate: gcovr filter corrected to the unit-tested `idps_core`
  scope and now **fails the build below 90% line coverage** (`--fail-under-line 90`)
- README: compliance badges, supply-chain compliance section, coverage-scope
  statement, updated CI and documentation tables
- Project version bumped to 1.1.0 (CMake + SBOM, version-sync enforced by CI)

---

## [1.0.0] — 2026-06-02

### Initial public release — norxs Technology LLC

This release delivers the complete four-module reference IDPS for SOME/IP and TSN
automotive Ethernet protection on NXP S32G (Cortex-A53), targeting ASIL-D deployments
under ISO 26262, UN R155, and ISO/SAE 21434.

### Added — Protocol Layer

#### `SomeIpDissector` — Zero-copy SOME/IP frame parser
- Zero-copy parsing: `payloadPtr` aliases caller buffer; no memcpy on critical path
- Big-endian shift-and-OR field extraction (MISRA C++:2008 Rule 5-0-15 compliant)
- Five structural validation guards: null pointer, min length (16 B), protocol version, message type, length-field coherence
- `SomeIpMsgType` enum covering all 10 defined message types; unknown values → `kUnknown`
- `ParseResult` discriminated struct — no exceptions; caller checks `.ok` before use

### Added — Policy Layer

#### `EvPowertrainPolicy` — Compile-time EV whitelist in `.rodata`
- `constexpr std::array<CallerRestrictionRule, 1>` — BMS::SetMaxChargeCurrent restricted to VCU (0x0055)
- `constexpr std::array<RateLimitRule, 1>` — Inverter::TorqueRequest ceiling at 1 000 req/s
- All policy data placed in `.rodata` section; immune to runtime tampering (ISO 26262-6 §8.4.5)

### Added — Detection Layer

#### `RuleEngine` — Context-aware DPI evaluation engine
- Three-stage evaluation pipeline: SD-flood → caller restriction → rate limit → PASS
- SOME/IP-SD flood detection: configurable `kSdFloodThreshold` (default 500 frames/s, UN R155 §7.3.3)
- Per-rule saturation counters (`uint32_t`); reset via `tickSecond()` — no background thread needed
- `EvalResult` carries both `ActionType` verdict and `ViolationReason` for structured DLT output

### Added — Enforcement Layer

#### `ActionEngine` — AUTOSAR DLT emit and circular alert log
- Structured DLT ASCII log: reason code, Service ID, Method ID, Client ID, attacker IPv4
- Bespoke integer-to-ASCII formatters (hex16, dec32) — zero heap allocation, O(1) bounded
- 32-entry circular `AlertRecord` log (16 bytes/record, 512 bytes total) — ISO 26262 §7.4.2
- Dependency-injected `DltWriteFn` pointer — unit-testable without live DLT daemon
- Saturating `m_totalDrops` counter for CSMS telemetry

---

*(c) 2026 norxs Technology LLC. All rights reserved.*
