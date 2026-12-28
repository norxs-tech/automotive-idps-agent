# NIST Cybersecurity Framework 2.0: norxs automotive-idps-agent

**Revision:** 2.1.4
**Date:** 2026-12-28
**(c) 2026 norxs Technology LLC. All rights reserved.**

This document maps the agent and the way we develop it to the six functions of the NIST
Cybersecurity Framework 2.0. It is a self-assessment.

**[P]** is a property of the product, **[D]** a practice in this repository.

| Function | Category | Implementation |
|----------|----------|----------------|
| **GOVERN** | GV.OC Organizational Context | [D] Purpose, scope and limits in [`README.md`](../README.md) |
| | GV.RM Risk Management Strategy | [D] Assessment of threats according to ISO/SAE 21434 ([TARA](TARA_EV_Powertrain.md)), of hazards according to ISO 26262 ([HARA](HARA_EV_Powertrain.md)) |
| | GV.PO Policy | [D] [`SECURITY.md`](../SECURITY.md), [`CONTRIBUTING.md`](../CONTRIBUTING.md), [OpenChain mapping](OPENCHAIN_COMPLIANCE.md) |
| | GV.SC Cybersecurity Supply Chain Risk Management | [D] SPDX bill of materials, compared with the source tree in CI; workflow actions pinned to a commit; dependency review for pull requests |
| **IDENTIFY** | ID.AM Asset Management | [D] Assets of the example in the TARA, section 1.1; bill of materials |
| | ID.RA Risk Assessment | [D] Ten threat scenarios with treatment and residual risk |
| | ID.IM Improvement | [D] Every change of the behavior comes with a test ([`CONTRIBUTING.md`](../CONTRIBUTING.md)); releases in [`CHANGELOG.md`](../CHANGELOG.md) |
| **PROTECT** | PR.AA Identity Management, Authentication and Access Control | [P] Restricted methods are accepted from their client only. Client ID and address do not replace authentication, see TARA, section 4 |
| | PR.DS Data Security | [P] E2E Profile 4 detects corrupted, repeated and lost torque requests |
| | PR.PS Platform Security | [P] No capabilities after the start, service with a user of its own and restricted system calls, position-independent program with read-only relocations |
| | PR.IR Technology Infrastructure Resilience | [P] Limits for requests and service discovery messages |
| **DETECT** | DE.CM Continuous Monitoring | [P] Every frame of the interface is decoded; losses in the receive ring are counted and reported |
| | DE.AE Adverse Event Analysis | [P] Records with reason, method, client ID, source address, number and times |
| **RESPOND** | RS.MA Incident Management | [D] Process for vulnerabilities of the agent in [`SECURITY.md`](../SECURITY.md) |
| | RS.AN Incident Analysis | [P] 32 records in memory and the log of the platform |
| | RS.MI Incident Mitigation | [P] In-line mode does not forward a frame with a violation |
| **RECOVER** | RC.RP Incident Recovery Plan Execution | [P] The service manager restarts the agent. It keeps no state that would have to be restored; a restarted sender is accepted again after two seconds at most |

Monitoring of a vehicle fleet, evaluation of incidents and communication with authorities
belong to the cybersecurity management system of the manufacturer.

(c) 2026 norxs Technology LLC
