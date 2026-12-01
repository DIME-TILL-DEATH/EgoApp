# Integration tests (T5)

This directory is reserved for cross-component integration tests introduced by T5. Keep focused unit suites in the parent `tests/` directory. T5 tests should exercise assembled components and real collaborator wiring with deterministic temporary fixtures, without duplicating service and facade contracts already covered by unit tests.
