## Summary

<!-- What does this change do, and why? -->

Closes #

## Checklist

- [ ] No heap allocation, exceptions or dynamic containers in `src/` and `include/`
- [ ] Every length from the network is checked before the access
- [ ] New or changed behaviour has a test that fails without the change
- [ ] All tests pass with AddressSanitizer and UndefinedBehaviorSanitizer
- [ ] `tests/integration/test_agent.py` passes (changes of sockets, main loop or privileges)
- [ ] `CHANGELOG.md` is updated, and the TARA if a threat or a countermeasure changes
- [ ] `NOTICE` and the bill of materials are updated (`python3 tools/generate_sbom.py`)

Please report vulnerabilities in private, see `SECURITY.md`.
