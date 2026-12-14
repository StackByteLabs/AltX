# AltX v1.1.2 verification

The Windows integration test compiles the timer source into a hidden test window. It substitutes test functions for keyboard injection, focus and window display calls. The test records the key events in memory. It sends no shortcuts to other applications.

## Full timing check

Use Tiny C Compiler 0.9.27 for Windows x64. Run this command in the extracted source folder and substitute your compiler location.

```powershell
.\scripts\Test.ps1 -TccPath 'C:\Tools\tcc\tcc.exe'
```

The timer runs for 10 seconds before the first press and another 600 seconds before the second. The test reports both elapsed times and expects zero failures. Ordinary Windows scheduling delays can affect the measurements.

The test checks the order of the four events, from Left Alt down and X down through X up and Left Alt up. It checks scan codes, release flags, incomplete input batches, failed cleanup, late timer events and shutdown.

## Short check

Add `-StartupOnly` to test the 10-second startup, key events, cleanup and shutdown without waiting for the repeat interval.

These tests cover local timer and input construction behavior. They do not measure gameplay, confirm that any application accepts the shortcut or establish that a service permits automation.
