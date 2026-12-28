# Coverage Record

**Tools:** GCC 14, `-fcondition-coverage`, `tools/check_mcdc.py`
**Scope:** the modules with unit tests: `ActionEngine`, `E2eProfile4`, `EthernetDecoder`,
`FrameInspector`, `RuleEngine`, `RxRing`, `SomeIpDissector`

| Decisions | Result |
|---|---:|
| With several conditions: conditions with MC/DC | **81 of 81** |
| With one condition: true and false | **60 of 62** |

CI runs the tool on every push. It fails if a condition is open that is not in the table below, and
also if a decision of the table is complete.

## Decisions with one outcome

Both have one condition.

| File | Decision | Reason |
|---|---|---|
| `src/ActionEngine.cpp` | `if (m_len < (m_text.size() - 1U))` | The longest message has 109 characters, the buffer 128. The check protects the buffer if a text becomes longer |
| `src/RxRing.cpp` | `for (uint32_t turn = 0U; turn <= m_blockCount; ++turn)` | The loop ends earlier through a frame or a block that the kernel owns. The limit counts only if the kernel hands over blocks as fast as the agent returns them |

## Counters at their largest value

Three counters stop at 2^32 - 1. The tests set them shortly before this value, so that they do not have
to count to it. The production code is the same as without the tests.

## Check of the tests

Coverage shows that a condition was exercised. Whether a test would notice an error in it is another
question: every condition of the seven modules was replaced by true and by false, one at a time, and
the tests ran with AddressSanitizer and UndefinedBehaviorSanitizer. These are 282 replacements. The
compiler refuses two of them, both in the calculation of the CRC table. The tests found 277 of the
other 280. Three have no effect on the result:

| Condition replaced by true | Reason |
|---|---|
| `m_len < (m_text.size() - 1U)` in `ActionEngine.cpp` | The first row of the table above |
| `turn <= m_blockCount` in `RxRing.cpp` | The second row of the table above |
| `m_framesLeft == 0U` in `RxRing.cpp`, at the beginning of a block | The first frame of the block is read one turn of the loop later |

## Scope

- `main`, `IdpsAgent`, `PacketCapture`, `FrameTransmitter` and `InterfaceIndex` need sockets. The
  integration test runs the complete agent on virtual interfaces, in CI with every push.
- The figures are those of the host. The vehicle programme measures the coverage of its integration on
  its processor, and qualifies the compiler and gcov for this use (ISO 26262-8, clause 11).
