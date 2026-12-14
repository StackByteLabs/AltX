# AltX v1.1.2

**StackByteLabs** · Fixed keyboard timer for Windows x64

AltX presses **Left Alt + X** after a 10-second delay and repeats every 10 minutes. Both the shortcut and interval are fixed in this version.

**Star Citizen account risk.** Section IV of the [RSI Terms of Service](https://robertsspaceindustries.com/en/tos) prohibits using or distributing automation and macro software in connection with RSI services. Using AltX in Star Citizen could result in suspension or loss of account access. Use it only where automation is permitted. The tests for this release do not establish game compatibility or protection against an inactivity timeout.

## Download v1.1.2

- [Windows x64 ZIP](https://github.com/StackByteLabs/AltX/releases/download/v1.1.2/AltX-windows-x64.zip) includes the portable app and instructions.
- [Source ZIP](https://github.com/StackByteLabs/AltX/releases/download/v1.1.2/AltX-source.zip) includes the code, resources and build scripts.
- [SHA-256 checksums](https://github.com/StackByteLabs/AltX/releases/download/v1.1.2/SHA256SUMS.txt) let you verify either ZIP.

The executable is unsigned. To check a download, run `Get-FileHash .\AltX-windows-x64.zip -Algorithm SHA256` in PowerShell and compare the result with the matching line in `SHA256SUMS.txt`.

## Start and stop

1. Extract the Windows ZIP into a folder you want to keep. Open `AltXTimer.exe`. The timer starts stopped.
2. Click **Activate**. AltX minimizes. Focus the intended application within 10 seconds.
3. Keep that application in focus. AltX sends the first shortcut after 10 seconds, then repeats every 10 minutes.
4. To stop, restore AltX from the taskbar and click **Deactivate**. This closes the program. Closing the window or pressing **Esc** while AltX has focus also stops it.

**Any foreground application can receive the shortcut.** Version 1.1.2 does not check the application's name. Switching windows can send the shortcut to a browser, editor or other program. Stop the timer before switching tasks.

AltX skips a press if its own window is in focus or you are holding Alt, Ctrl, Shift, a Windows key or X. It tries again at the next interval. Some applications reject simulated input.

Only one AltX window runs at a time. Opening AltX again restores the existing window, even if you launched a different version. Close the running version before switching.

## Build and test

Use Tiny C Compiler 0.9.27 for Windows x64. Open PowerShell in the extracted source directory and substitute your compiler path.

```powershell
.\scripts\Build.ps1 -TccPath 'C:\Tools\tcc\tcc.exe'
.\scripts\Test.ps1 -TccPath 'C:\Tools\tcc\tcc.exe'
```

The [integration test](docs/VERIFICATION.md) uses real timers in a hidden window and intercepts all keyboard output. The full run takes just over 10 minutes. The included [Windows resources](assets/README.md) are ready to link.

Copyright (c) 2026 StackByteLabs. [MIT license](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.txt).
