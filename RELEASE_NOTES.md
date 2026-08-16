# Release 1.0.0

Initial reference release of the Universal Packet Forwarding Engine.

## Included

- C17 portable routing/frame engine.
- Four runnable Linux hardware profiles.
- Four embedded/standalone board ports and GNU cross-build definitions.
- Python/Tkinter project editor, validator, generator, status client, and staged deployment workflow.
- Eight-node example project, Linux configurations, systemd template, source-level manuals, and MIT license.

## Verification performed

`make -j2 check` passed from a clean tree with GNU GCC, including:

- strict warning-as-error builds;
- six C test groups;
- four Python model tests;
- all Linux example and GUI-generated configuration validations;
- all default and GUI-generated embedded host-stub builds; and
- a live UDP/CRC/control-plane integration smoke test.

Address/undefined-behavior sanitizer execution of the portable C test suite also passed with leak detection disabled because LeakSanitizer is unavailable in the ptraced execution environment. The forwarding core performs no heap allocation.

Vendor GNU cross-compilers and board SDK/BSP packages were not installed in the release environment, so final firmware linking/flashing remains a hardware-lab step. The required tools and commands are in `docs/COMPILER_MATRIX.md`.
