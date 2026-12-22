# Threat Analysis and Risk Assessment — norxs automotive-idps-agent

**Revision:** 2.0.0
**Date:** 2026-12-22
**Method:** ISO/SAE 21434:2021, clause 15
**Related:** [HARA_EV_Powertrain.md](HARA_EV_Powertrain.md)
**(c) 2026 norxs Technology LLC. All rights reserved.**

---

## 1. Scope

The analysis covers the powertrain zone of the example policy and the agent itself. Vehicle
and network are not known here, so impact and attack feasibility are qualitative ratings of
the authors. A vehicle project repeats the assessment for its own architecture.

### 1.1 Assets

| ID | Asset | Property |
|----|-------|----------|
| A-01 | Limit for the charge current, `BMS::SetMaxChargeCurrent` | integrity |
| A-02 | Torque request, `Inverter::TorqueRequest` | integrity, availability |
| A-03 | SOME/IP service discovery | availability |
| A-04 | Records and log messages of the agent | integrity, availability |
| A-05 | Policy of the agent | integrity |
| A-06 | Operation of the agent | availability |

### 1.2 Attacker

Can send and read frames in the zone, for example through a manipulated control unit or a
device at a diagnostic connector. Does not control the vehicle control unit, the switch or
the gateway unless a threat says so.

---

## 2. Threat Scenarios

| ID | Threat | Assets | Impact | Feasibility | Treatment |
|----|--------|--------|--------|-------------|-----------|
| **T-01** | Another node sets the limit for the charge current | A-01 | severe | medium | reduce, CM-01 |
| **T-02** | A node sends torque requests of its own or in large numbers | A-02 | severe | medium | reduce, CM-01, CM-02 |
| **T-03** | A recorded torque request is sent again | A-02 | severe | medium | reduce, CM-03 |
| **T-04** | The payload of a torque request is changed on the way | A-02 | severe | low | reduce, CM-03; see section 4 |
| **T-05** | Flood of service discovery messages | A-03 | major | high | reduce, CM-02 |
| **T-06** | A message is hidden from the inspection: behind an accepted message, behind VLAN tags or IP options, in fragments, over TCP or IPv6 | A-01, A-02 | severe | high | reduce, CM-04 |
| **T-07** | Many violations displace earlier records or fill the log | A-04 | moderate | high | reduce, CM-05 |
| **T-08** | A crafted frame uses an error of the agent to run code or to stop it | A-04, A-05, A-06 | severe | low | reduce, CM-06, CM-07 |
| **T-09** | High load: the agent loses frames before the inspection | A-06 | major | medium | reduce, CM-08; see section 4 |
| **T-10** | A process with root rights on the gateway changes or stops the agent | A-05, A-06 | severe | low | transfer to the platform, see section 4 |

---

## 3. Countermeasures

| ID | Countermeasure | Code | Tests |
|----|----------------|------|-------|
| **CM-01** | A restricted method is accepted from its client only, with client ID, IP address and message type; responses are accepted from the server only | `RuleEngine::evaluate()` | `RuleEngine.RestrictedMethodNeedsClientIdAndAddress`, `RuleEngine.NotificationWithARestrictedMethodIsAViolation` |
| **CM-02** | Limits for requests and service discovery messages per second | `RuleEngine::evaluate()` | `RuleEngine.RequestsAboveTheLimitAreViolations`, `RuleEngine.ServiceDiscoveryFlood` |
| **CM-03** | E2E Profile 4 with length, counter, data ID and CRC. Refused messages do not move the reference of the counter | `e2eP4Check()` | `E2eProfile4.EveryChangedBitIsFound`, `E2eProfile4.RefusedMessagesDoNotMoveTheCounter` |
| **CM-04** | Every message of a datagram is evaluated, and every byte has to belong to a message. VLAN tags, IP options and extension headers are followed. What cannot be inspected on a SOME/IP port, and every fragment, is a violation | `EthernetDecoder`, `FrameInspector` | `Inspector.ViolationBehindAnAcceptedMessageIsFound`, `Inspector.BytesBehindTheLastMessageAreAViolation`, `Inspector.WhatCannotBeInspectedIsAViolation` |
| **CM-05** | Repeated violations of one kind share a record with a counter. The log gets at most 32 messages about new kinds per second and one summary per record | `ActionEngine` | `ActionEngineTest.FloodOfOneKindIsOneRecordAndOneMessagePerSecond`, `ActionEngineTest.OldestRecordMakesRoom` |
| **CM-06** | Length fields are compared with the received bytes before every access. Sanitizers and fuzzing run with every push | all decoders | `EthernetDecoder.EveryCutFrameIsMalformed`, `RxRingTest.OffsetsOutsideTheBlockAreNotFollowed`, `tests/fuzz_inspector.cpp` |
| **CM-07** | The agent gives up all capabilities before it reads the first frame. The service runs as a user of its own with a restricted file system and set of system calls | `dropPrivileges()`, `deploy/` | integration test and CI step for the service |
| **CM-08** | The kernel counts lost frames, and the agent reports them once per second. The number of frames per round is limited, so that one interface cannot block the other | `IdpsAgent` | code review |

---

## 4. Residual Risk

| Threat | Residual risk |
|--------|---------------|
| T-01, T-02 | An attacker in the same network can use the IP address and the client ID of the vehicle control unit. The switch has to bind addresses to ports |
| T-03, T-04 | E2E Profile 4 uses no key. An attacker who knows the data ID can compute a valid header. A project that has to cover this uses a message authentication code (AUTOSAR SecOC) or MACsec; the receiver checks it |
| T-02, T-05 | Rates are counted in fixed windows of one second. The first messages of a flood pass until the limit is reached. The switch limits the rate per port |
| T-07 | There are 32 records in memory. An attacker who produces many different kinds of violations can displace earlier records; their number is counted (`overwrittenRecords()`). The log on the platform keeps the messages |
| T-09 | Monitoring does not see lost frames. In-line mode does not forward them, so the attack becomes a loss of availability |
| T-10 | Whoever has root rights on the gateway can replace the agent. Secure boot, verified file systems and mandatory access control belong to the platform |
| all | In monitoring mode the violation is recorded after the frame has reached its receiver |

---

## 5. Cybersecurity Goals

| Goal | Text | Threats |
|------|------|---------|
| **CG-01** | Restricted methods are used by their permitted client only | T-01, T-02 |
| **CG-02** | Repeated and corrupted torque requests are detected | T-03, T-04 |
| **CG-03** | The rate of torque requests and service discovery messages is limited | T-02, T-05 |
| **CG-04** | SOME/IP traffic that cannot be inspected is detected | T-06 |
| **CG-05** | Violations are recorded, also during a flood | T-07 |
| **CG-06** | The agent adds no new way into the gateway | T-08 |

---

## 6. UN R155

UN R155 asks the manufacturer to detect and to answer attacks on its vehicles and to monitor
the fleet. The agent is one source for this monitoring: its records name the kind of
violation, the method, the sender, the number and the time. Transfer to a security operations
centre, evaluation across vehicles and the reaction are part of the cybersecurity management
system of the manufacturer.

Paragraph numbers are not given, because this repository is not evidence for a type approval.

---

*(c) 2026 norxs Technology LLC. All rights reserved.*
