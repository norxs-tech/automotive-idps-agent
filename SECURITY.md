# Security Policy

norxs Technology LLC

This policy covers the automotive-idps-agent reference implementation. It follows the
**OpenChain Security Assurance Specification (ISO/IEC 18974)** and the
**NIST Cybersecurity Framework**. The mappings are in
[`docs/OPENCHAIN_COMPLIANCE.md`](docs/OPENCHAIN_COMPLIANCE.md) and
[`docs/NIST_CSF_Mapping.md`](docs/NIST_CSF_Mapping.md).

---

## Supported Versions

| Version | Supported |
|---------|-----------|
| 2.0.x   | Yes |
| 1.x     | No. Please update: these versions did not inspect live traffic, see [CHANGELOG.md](CHANGELOG.md) |

---

## Reporting a Vulnerability

If you discover a security vulnerability in this repository, please report it
**privately** — do not open a public GitHub issue.

- **Email:** security@norxs.com (subject line: `[SECURITY] automotive-idps-agent`)
- **Web:** https://www.norxs.com/ — contact form (select security topic)

Please include:

1. Affected file(s) and commit hash or release version
2. A description of the vulnerability and its potential impact
3. Steps to reproduce, for example a packet capture without personal data
4. Any suggested remediation, if available

### What to expect

| Stage | Target |
|-------|--------|
| Acknowledgement of report | within 2 business days |
| Initial triage and severity assessment (CVSS v3.1) | within 7 business days |
| Fix for critical and high severity | within 30 days |
| Fix for medium and low severity | within 90 days |
| Coordinated disclosure | after fix is released, credit given unless anonymity requested |

---

## Scope Notes for This Reference Implementation

The following properties are known and documented in the README under "Status and
Limitations":

- **Client ID, IP address and E2E header can be forged** by an attacker in the same network
  who knows them.
- **Monitoring mode does not stop a frame.**
- **Rates are counted in fixed windows** of one second.
- **SOME/IP over TCP and IPv6 is reported, not inspected.**

A way to get a SOME/IP message past the inspection unnoticed, to stop or to take over the
agent with a frame, to forward a frame that has been refused, or to make the agent refuse the
messages of the real sender is in scope and very welcome.

---

## Security Verification Applied to This Repository

- AddressSanitizer and UndefinedBehaviorSanitizer on all tests, with GCC and Clang
- Test of the agent on virtual interfaces, in both modes
- Fuzzing from the Ethernet header to the verdict
- CodeQL, cppcheck and clang-tidy on every push
- Scan for heap allocation, exceptions and dynamic containers
- Actions of the workflows pinned to a commit

---

*(c) 2026 norxs Technology LLC. All rights reserved.*
