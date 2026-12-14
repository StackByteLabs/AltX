# Verifying AltX v2

The v2 tests run on Windows with a hidden window. They intercept keyboard output, focus changes and window activation. They use the actual AltX controls, message handler and Windows timers. The test does not send shortcuts to Star Citizen or any other application.

## Reproduce the tests

Use Tiny C Compiler 0.9.27 for Windows x64. Adjust the compiler path as needed.

```powershell
.\scripts\Test.ps1 -TccPath 'C:\Tools\tcc\tcc.exe'
```

The standard run checks the ten-second startup delay followed by a one-second repeat. Use `-FiveMinutes` to time the Shift + Ctrl + A example, `-TenMinutes` for the original 600-second interval or `-StartupOnly` to stop after the first press. A passing run reports zero failures.

## What the tests check

- Fresh settings, strict interval limits and portable settings round trips. Malformed or repeated keys cannot arm an invalid configuration.
- One to three keys, cancellation, auto-repeat suppression and a rejected fourth key. Left and right modifiers, navigation keys, numpad keys and extended Enter have distinct input descriptors.
- Setting **00:05:00** requests a **300,000 ms** Windows repeat timer. **Shift + Ctrl + A** produces Shift down, Ctrl down, A down, A up, Ctrl up and Shift up.
- A missed focus check or a held key skips the press. A partial batch releases only the remaining keys in reverse order. A failed cleanup stops the timer and shows a manual release instruction.
- Duplicate or stale timer messages cannot send an extra first press or type after shutdown.

## Scope

This release was built for Windows x64. The integration harness intercepts all keyboard output and uses controlled foreground checks.

These checks do not establish that the game accepts a shortcut, performs a particular action or prevents a timeout. No live in-game v2 test was performed. [Earlier v1 testing](https://github.com/StackByteLabs/AltX/blob/v1.1.2/docs/VERIFICATION.md) applies to that version only.

The executable is unsigned. Compare both downloaded ZIP files with SHA256SUMS.txt to check integrity.
