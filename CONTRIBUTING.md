# Contributing to norxs automotive-idps-agent

norxs Technology LLC

Thank you for your interest in contributing. The rules below apply to every change.

## License Agreement

By submitting a pull request, you agree to two licenses for your contribution:

1. Everybody receives it under the **norxs Reference Implementation License v1.0** (see `LICENSE`).
2. norxs Technology LLC receives a perpetual, worldwide, irrevocable, royalty-free license to use,
   modify, sublicense and distribute it under other terms as well, including those of a commercial
   license.

You keep the copyright. Submit your own work only. If your employer holds rights to the code you
write, you need its permission first.

## Coding Standard

The code follows AUTOSAR C++14. CI checks these rules for `src/` and `include/`:

| Subject | Rule |
|---------|------|
| Language | C++14 without compiler extensions, no warning with the options of `CMakeLists.txt` |
| Memory | No `new`, `malloc` or dynamic container. Sizes are constants |
| Errors | No exceptions. Functions return a status |
| Loops | Bounded by a constant or by the length of the frame |
| Stack | At most 512 bytes per function |
| Lengths | Every length from the network is compared with the received bytes before the access. Compare without an addition that could overflow |
| Byte order | Values from the network are read with the functions of `Wire.hpp` |
| Counters | Stop at their maximum or are meant to wrap; a comment says which |

Functions of the operating system belong into the Linux part (`PacketCapture`,
`FrameTransmitter`, `InterfaceIndex`, `IdpsAgent`, `main.cpp`). `idps_core` stays portable.

### File header

```cpp
// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        [file name]
 * @brief       [What the file does and what its user has to know]
 * @project     automotive-idps-agent
 * @standards   [Standards that the file implements or follows]
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */
```

## Tests

- Every change of the behavior comes with a test that fails without the change.
- Coverage of the portable modules and of `RxRing`: at least 95 % of the lines and 90 % of
  the branches, and MC/DC for every condition that is not listed in `docs/COVERAGE_RECORD.md`
  (`python3 tools/check_mcdc.py`). CI checks all of them.
- A new input format extends `tests/fuzz_inspector.cpp`, so that the fuzzer reaches it.
- A change of sockets, main loop or privileges extends `tests/integration/test_agent.py`.

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DIDPS_ENABLE_SANITIZERS=ON
cmake --build build
ctest --test-dir build --output-on-failure
sudo python3 tests/integration/test_agent.py build/automotive-idps-agent
```

## Pull Request Process

1. Fork the repository and create a branch from `main`.
2. Update `CHANGELOG.md`, and `docs/TARA_EV_Powertrain.md` if a threat or a
   countermeasure changes.
3. Run `python3 tools/generate_sbom.py` when files have been added, removed or changed.
4. Open a pull request against `main`. All CI jobs have to pass.

## Security Vulnerabilities

Please do not open a public issue or pull request. [`SECURITY.md`](SECURITY.md) describes
the private way.

## Contact

https://norxs.com · contact@norxs.com

(c) 2026 norxs Technology LLC
