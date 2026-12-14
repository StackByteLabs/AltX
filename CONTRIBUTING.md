# Contributing to AltX

AltX v2 is a small, native Windows timer. Keep changes focused. Preserve foreground checks, complete key release, explicit activation and full shutdown. Avoid polling, background services, networking and automatic startup.

For a bug report, include the AltX and Windows versions, keyboard layout, shortcut, interval, focus state and steps to reproduce the problem. State whether you used a release executable or built from source.

For code changes, run `scripts/Test.ps1` with Tiny C Compiler for Windows x64. The hidden test intercepts keyboard injection. See [verification](docs/VERIFICATION.md).

Contributions are made under the project's [MIT License](LICENSE).
