# Coverage Record

**Tools:** GCC 14, `-fcondition-coverage`, `tools/check_mcdc.py`
**Scope:** the modules with unit tests: `ActionEngine`, `E2eProfile4`, `EthernetDecoder`,
`FrameInspector`, `RuleEngine`, `RxRing`, `SomeIpDissector`

| Decisions | Version 2.0.0 | Version 2.1.1 |
|---|---:|---:|
| With several conditions: conditions with MC/DC | 80 of 81 | **81 of 81** |
| With one condition: true and false | 57 of 62 | **60 of 62** |

CI runs the tool on every push. It fails if a condition is open that is not in the table below, and
also if a decision of the table is complete.

## Open decisions

Both have one condition.

| File | Decision | Reason |
|---|---|---|
| `src/ActionEngine.cpp` | `if (m_len < (m_text.size() - 1U))` | The longest message has 109 characters, the buffer 128. The check protects the buffer if a text becomes longer |
| `src/RxRing.cpp` | `for (uint32_t turn = 0U; turn <= m_blockCount; ++turn)` | The loop ends earlier through a frame or a block that the kernel owns. The limit counts only if the kernel hands over blocks as fast as the agent returns them |

## Counters at their largest value

Three counters stop at 2^32 - 1. The tests set them shortly before this value, because no test can count
that far. The production code is the same as without the tests.

## Check of the tests

Coverage shows that a condition was exercised, not that a test would notice an error in it. The
condition that was open before, `offset <= blockSize` in `RxRing.cpp`, was therefore replaced by `true`.
The tests found it; those of version 2.0.0 had not. Without this condition, an offset behind the end of
a block would make the agent read the next block as if it belonged to this one.

## Not measured

- `main`, `IdpsAgent`, `PacketCapture`, `FrameTransmitter` and `InterfaceIndex` need sockets. The
  integration test in CI runs them on virtual interfaces, without a measurement of the coverage.
- Coverage on the Cortex-A53.
- The fitness of compiler and gcov for this purpose (ISO 26262-8, clause 11).
