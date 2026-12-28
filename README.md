# Automotive IDPS Agent

Intrusion detection and prevention for SOME/IP at a zonal gateway, as a monitor or in line.
A reference implementation by [norxs Technology LLC](https://www.norxs.com/).

[![CI](https://github.com/norxs-tech/automotive-idps-agent/actions/workflows/ci.yml/badge.svg)](https://github.com/norxs-tech/automotive-idps-agent/actions/workflows/ci.yml)
[![CodeQL](https://github.com/norxs-tech/automotive-idps-agent/actions/workflows/codeql.yml/badge.svg)](https://github.com/norxs-tech/automotive-idps-agent/actions/workflows/codeql.yml)

| | |
|---|---|
| **Version** | 2.1.4 · [Releases](https://github.com/norxs-tech/automotive-idps-agent/releases) · [Changes](CHANGELOG.md) |
| **Language** | C++14, AUTOSAR C++14 guidelines |
| **Target** | Linux on a Cortex-A53, for example the NXP S32G |
| **Designed for** | ISO/SAE 21434, UN R155 |
| **Compliance** | [ISO/IEC 5230 and ISO/IEC 18974](docs/OPENCHAIN_COMPLIANCE.md) · [NIST CSF 2.0](docs/NIST_CSF_Mapping.md) |
| **Part of** | [Zonal E/E reference stack](https://www.norxs.com/capability/zonal#automotive-idps-agent), www.norxs.com |
| **Bill of materials** | [SPDX 2.3](sbom/automotive-idps-agent.spdx.json) |
| **License** | [norxs Reference Implementation License v1.0](LICENSE) |

## Overview

A C++14 reference implementation of an intrusion detection and prevention system for the
Ethernet network of a vehicle. It is a Linux service, meant for the application cores of a
zonal gateway such as the NXP S32G. It inspects SOME/IP messages and compares them with a
policy: who may use a method, how often, and with which end-to-end protection.

| Mode | Connection | Effect of a violation |
|------|-----------|-----------------------|
| **Monitoring** | One interface, for example the mirror port of the switch | The violation is recorded and written to the log. The frame has already reached its receiver |
| **In-line** | Between two interfaces. Every frame passes through the agent | The frame is not forwarded, and the violation is recorded |

The part that decides about a frame, from the Ethernet header to the verdict, uses no
function of the operating system. It can be tested on any host and used without this
service, see [Integration](#integration).

The tasks of the integrator are listed under [Status and limitations](#status-and-limitations).

![Structure of the agent: capture, decoder, dissector, rule engine, action engine and transmitter](docs/img/structure.svg)

## Verification

| Check | Result |
|-------|--------|
| Unit tests (GoogleTest, ASan and UBSan, GCC and Clang) | **65 of 65 passed** |
| Coverage of the modules that run without a socket | **99.8 % lines / 100 % functions / 99.4 % branches** (gcovr) |
| MC/DC of these modules | **81 of 81** conditions in decisions with several conditions; of the decisions with one condition, 60 of 62 have been true and false. The [coverage record](docs/COVERAGE_RECORD.md) gives the reason for the others |
| Every condition of these modules replaced by true and by false, one at a time | **277 of 280** errors found by the tests, the others have no effect ([coverage record](docs/COVERAGE_RECORD.md)) |
| E2E Profile 4 | example values of the AUTOSAR specification R22-11 and the check value of the CRC |
| Agent on virtual interfaces in three network namespaces, both modes, with and without sanitizers | runs in CI |
| Fuzzing from the Ethernet header to the verdict (libFuzzer) | 120 s with every push |
| cppcheck (`--enable=all`), clang-tidy | 0 findings |
| CodeQL (`security-and-quality`) | no open finding, checked with every push |
| Cortex-A53 build | largest stack frame 448 bytes, limit 512 bytes |
| Pattern scan: exceptions, heap allocation, dynamic containers, mutexes | 0 occurrences |

The time for one frame depends on processor, clock and compiler. `idps_benchmark` measures
it on your target, from the Ethernet header to the verdict.

### Platforms

The following platforms (OS/CPU combinations) are tested in CI with every change. The tests of a
release run on its source archive, on x86_64 and aarch64.

| OS | CPU | Compiler |
|---|---|---|
| Linux | x86_64 | GCC 13 and Clang 18 with ASan and UBSan; GCC 13, optimized |
| Linux | aarch64 | GCC 13, optimized for the Cortex-A53 |

## Violations

| Reason | Meaning |
|--------|---------|
| `UNAUTHORISED_CALLER` | A restricted method is used with another client ID, from another IP address or with a message type that does not belong to it. Responses have to come from the server |
| `E2E` | A request of a protected method has a wrong length, data ID or CRC, or its counter is repeated or out of sequence |
| `RATE_EXCEEDED` | More requests in one second than the policy allows. Only requests of the permitted sender count, so that others cannot use up its share |
| `SD_FLOOD` | More service discovery messages in one second than the policy allows |
| `MALFORMED` | Length fields contradict each other, unknown message type or protocol version, or bytes that belong to no message |
| `NOT_INSPECTABLE` | IP fragment, truncated frame, or TCP or IPv6 on a SOME/IP port. The network of the example does not use them for SOME/IP |

A datagram may hold several SOME/IP messages. The agent evaluates all of them, and one
violation is enough to refuse the frame. Frames without SOME/IP, for example ARP or
diagnostics, are accepted.

### Example policy

| Method | Client | Server | Limit | E2E |
|--------|--------|--------|-------|-----|
| `BMS::SetMaxChargeCurrent` (0x1001 / 0x002A) | 0x0055, 192.0.2.10 | 192.0.2.20 | none | none |
| `Inverter::TorqueRequest` (0x1002 / 0x0010) | 0x0055, 192.0.2.10 | 192.0.2.30 | 1,100 per second | Profile 4, data ID 0x10020010 |

Service discovery is limited to 500 messages per second. SOME/IP is expected on UDP ports
30490 and 30501. All values are examples in
[`include/EvPowertrainPolicy.hpp`](include/EvPowertrainPolicy.hpp); a vehicle project
replaces them.

## Modules

| Module | Purpose |
|--------|---------|
| **EthernetDecoder** | Finds UDP and TCP ports behind up to two VLAN tags, IPv4 options and IPv6 extension headers. Compares every length field with the bytes that are there |
| **SomeIpDissector** | Reads the 16-byte SOME/IP header and checks protocol version, message type and length |
| **E2eProfile4** | AUTOSAR E2E Profile 4: length, 16-bit counter, data ID and CRC-32P4 |
| **EvPowertrainPolicy** | Example policy for the powertrain zone of an electric vehicle, as constants of the program |
| **RuleEngine** | Compares a message with the policy |
| **ActionEngine** | One record per kind of violation with first and last time and count; log messages with a limited rate |
| **FrameInspector** | Connects the modules above: frame in, verdict out |
| **RxRing · PacketCapture** | Receive ring of the kernel (TPACKET_V3) and its socket |
| **FrameTransmitter · InterfaceIndex** | Transmission of accepted frames in in-line mode, including the VLAN tag that the network interface has removed |
| **IdpsAgent · main** | Main loop, command line, release of the privileges |

## Status and limitations

- **Policy.** Identifiers, addresses and limits are examples. The integrator replaces them by the
  values of the communication design of the vehicle. The policy is compiled into the program.
- **Sender.** Client ID and IP address can be forged by a node on the same network. The
  rules are effective together with port, VLAN and address rules in the switch.
- **E2E protection** finds errors, repetition and loss. It uses no key, so an attacker who
  knows the format can compute a valid header. Protection against that needs a message
  authentication code (AUTOSAR SecOC) or MACsec.
- **Not inspected:** frames without IP (for example ARP, gPTP and MACsec), IP protocols other than
  UDP and TCP, and ports that are not in the policy. The agent accepts these frames. SOME/IP has to
  use UDP over IPv4: on its ports, TCP and IPv6 are violations. Service discovery messages are
  counted, their entries are not evaluated. Of a segmented message (SOME/IP-TP) the header of every
  segment is compared; a segmented request with E2E protection is a violation.
- **Rates** are counted in fixed windows of one second. Around the border of two windows
  up to twice the limit can pass within one second.
- **In-line mode** is a software path. It adds delay and jitter, and it interrupts the
  connection when the agent stops. It suits neither scheduled traffic with tight bounds
  nor time synchronization (IEEE 802.1AS), which belong in the switch. The receivers need
  their own supervision of missing messages.
- **Interfaces of the in-line mode** have no IP address, are not part of a bridge, and have
  receive offloads (GRO, LRO) switched off. Merged frames exceed the MTU and cannot be
  forwarded.
- **Overload.** When the ring of the kernel is full, frames are lost before the inspection.
  Monitoring then misses them, in-line mode does not forward them. The agent reports the
  loss once per second.
- **Logs** go to standard output with the priority prefixes of journald. The integrator connects
  them to AUTOSAR DLT or to a security operations center.
- The analyses in `docs/` cover the example policy. The vehicle programme adds the qualification of
  the tools (ISO 26262-8, clause 11), the threat analysis of the vehicle, the safety case and the
  certification.

## Build and test

Requirements: Linux, CMake 3.20 or later, a C++14 compiler (CI uses GCC 13 and Clang 18),
GoogleTest for the tests.

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DIDPS_ENABLE_SANITIZERS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

| Option | Purpose |
|--------|---------|
| `BUILD_TESTING` | Unit tests (default ON) |
| `IDPS_ENABLE_SANITIZERS` | AddressSanitizer and UndefinedBehaviorSanitizer |
| `IDPS_ENABLE_COVERAGE` | Instrumentation for gcov |
| `IDPS_ENABLE_BENCHMARK` | `idps_benchmark` |
| `IDPS_ENABLE_FUZZING` | `fuzz_inspector`, Clang only |

Cross-compilation for the Cortex-A53:

```bash
cmake -B build-a53 -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
  -DCMAKE_TOOLCHAIN_FILE=cmake/Toolchain-aarch64-linux-gnu.cmake
cmake --build build-a53
```

Test on virtual interfaces, as root and with iproute2:

```bash
sudo python3 tests/integration/test_agent.py build/automotive-idps-agent
```

## Operation

```
automotive-idps-agent [options] <interface>
  -i, --inline <interface>  forward accepted frames to and from this interface
  -c, --cpu <number>        run on this processor only
  -p, --priority <1-99>     real-time priority (SCHED_FIFO)
  -v, --verbose             write a message for accepted SOME/IP messages too
```

The start needs `CAP_NET_RAW`, and `CAP_SYS_NICE` for a real-time priority. The agent gives
up all capabilities before it reads the first frame.

`cmake --install` also installs a unit for systemd
([`deploy/automotive-idps-agent.service`](deploy/automotive-idps-agent.service)). It runs the
agent as a user of its own, without access to devices, home directories or other socket
families. The arguments are in `/etc/default/automotive-idps-agent`:

```
IDPS_ARGS=--priority 50 --inline eth1 eth0
```

Log of a violation, the first one and the summary one second later:

```
[IDPS] UNAUTHORISED_CALLER service=0x1001 method=0x002A client=0x0099 source=192.0.2.99 count=1
[IDPS] UNAUTHORISED_CALLER service=0x1001 method=0x002A client=0x0099 source=192.0.2.99 count=412
```

## Integration

A gateway with its own network driver, for example on a Cortex-M7, uses the library
`idps_core` without the Linux part:

```cpp
norxs::idps::FrameInspector inspector{&WriteLog, false};

// Received frame, before it is passed on
if (inspector.inspect(frame, length, lengthOnTheWire, NowMs()))
{
    Forward(frame, length);
}

// Once per second
inspector.tickSecond();
```

## Documentation

| Document | Content |
|---|---|
| [Architecture](docs/architecture.md) | Structure, decisions, memory, integration |
| [Threat analysis](docs/TARA_EV_Powertrain.md) | ISO/SAE 21434, clause 15 |
| [Hazard analysis](docs/HARA_EV_Powertrain.md) | ISO 26262-3 |
| [Coverage record](docs/COVERAGE_RECORD.md) | MC/DC, decisions with one outcome and their reasons, check of the tests |
| [ISO/IEC 5230, ISO/IEC 18974](docs/OPENCHAIN_COMPLIANCE.md) | License compliance and security assurance |
| [NIST CSF 2.0](docs/NIST_CSF_Mapping.md) | Mapping to the framework |
| [Changelog](CHANGELOG.md) | Content of the version |

## Releases

Every release is built by GitHub Actions from a tagged commit whose checks have passed. It
contains the source archive, the bill of materials, the results of the tests, SHA-256 checksums,
and signed attestations of the origin and of the tests. To check a download:

```bash
sha256sum --check SHA256SUMS
gh attestation verify automotive-idps-agent-2.1.4.tar.gz --repo norxs-tech/automotive-idps-agent
gh attestation verify automotive-idps-agent-2.1.4.tar.gz --repo norxs-tech/automotive-idps-agent \
  --predicate-type https://in-toto.io/attestation/test-result/v0.1
```

The releases meet [SLSA Build Level 2](https://slsa.dev/spec/v1.2/build-track-basics#build-l2-hosted-build-platform)
through [GitHub artifact attestations](https://docs.github.com/en/actions/concepts/security/artifact-attestations).

## Support and security

| Subject | Contact |
|---|---|
| Question, defect, proposal | [Issues](https://github.com/norxs-tech/automotive-idps-agent/issues) |
| Vulnerability | security@norxs.com, in private. See [SECURITY.md](SECURITY.md) |
| License, integration, work products | contact@norxs.com |

[CONTRIBUTING.md](CONTRIBUTING.md) describes the rules for changes.

## License

[norxs Reference Implementation License v1.0](LICENSE). The source can be read, compiled and
run for evaluation; use in a product requires a [commercial license](https://www.norxs.com/licensing).

norxs supplies the license together with the work that a vehicle programme needs:
a policy derived from the communication design of the vehicle, connection to AUTOSAR DLT and to
the monitoring of the fleet, ISO/SAE 21434 and UN R155 work products, integration and
maintenance.

(c) 2026 norxs Technology LLC
