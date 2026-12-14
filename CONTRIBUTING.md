# Contributing to AltX

When reporting a problem, include the AltX and Windows versions, keyboard layout, steps to reproduce it and what you observed. Remove personal data from logs and screenshots.

Version 1.1.2 uses a fixed Left Alt + X shortcut and a 10-minute repeat interval. Keep changes focused and preserve key release, timer cancellation and shutdown behavior. Avoid adding network dependencies, automatic startup or polling.

Run the [intercepted integration checks](docs/VERIFICATION.md) before submitting code. The tests work without sending input to a game or another application.

Contributions are covered by the [MIT license](LICENSE).
