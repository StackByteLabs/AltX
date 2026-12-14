# AltX Anti-AFK

A portable keyboard timer for Windows. Choose the original helmet wipe or record your own shortcut in **AltX v2**.

| Windows 10 or 11, 64-bit | What it does |
| --- | --- |
| [**Download v2**](https://github.com/StackByteLabs/AltX/releases/download/v2/AltX-windows-x64.zip) | Record one, two or three keys together. Set a repeat interval in hours, minutes and seconds. Skips a press if Star Citizen is out of focus. |
| [**Download v1**](https://github.com/StackByteLabs/AltX/releases/download/v1.1.2/AltX-windows-x64.zip) | The original v1.1.2. Two buttons, **Left Alt + X** every ten minutes. If you switch windows, the shortcut can go to another app. |

Both versions wait **ten seconds** after activation before the first press. Extract each ZIP into its own folder and run only one version at a time. [v2 release and checksums](https://github.com/StackByteLabs/AltX/releases/tag/v2) · [v1 release and checksums](https://github.com/StackByteLabs/AltX/releases/tag/v1.1.2)

> **Account risk**
> [RSI's Rules of Conduct, section IV](https://robertsspaceindustries.com/en/tos) prohibit using or distributing macro software. Automated key presses may put your account at risk. AltX is an independent project with no CIG approval. Use it only where you have permission.

## Set up v2

The gold **v2** icon distinguishes this version from the original blue **X**.

1. Choose **Extract All** and open **AltXTimer.exe**. The timer starts stopped.
2. Select **Record keys**. Hold one to three keys together and release. Press **Esc** during recording to keep the previous shortcut.
3. Enter the repeat interval, from **00:00:01** to **99:59:59**. Hours run from 00 to 99. Minutes and seconds each run from 00 to 59.
4. **Activate** saves your settings and minimizes the window. The first press is due ten seconds later. Each subsequent press is due after the interval you chose.
5. Restore AltX from the taskbar and select **Deactivate** to stop and exit. Closing the window or pressing **Esc** outside recording also exits.

For a **salute every five minutes**, use the keybind you already assigned to Salute in Star Citizen. If that is **Shift + Ctrl + A**, press those three keys together in the recorder and set **00:05:00**. AltX sends keys. It does not assign an action or change game settings.

**Restore defaults** brings back **Left Alt + X** every ten minutes. Select **Activate** to save. v2 stores only the interval and chosen keys in `AltX-v2.ini` beside the executable. If the folder is read-only, you can still run the timer for one session.

## Keyboard and focus

- Record letters, numbers, function keys, common punctuation, navigation keys, numpad keys and left or right modifiers. Press modifiers first. AltX releases keys in reverse order.
- Esc cancels recording. Windows keys, some system shortcuts such as Alt + F4, and mouse buttons are unavailable. Choose a binding that does not trigger a system or overlay shortcut.
- Keep Star Citizen in the foreground with keyboard focus. v2 checks for `StarCitizen.exe` before each press. A missing game, unrecognized window, held modifier or held bound key skips that press. The next attempt is at the next interval. Missed presses never queue.
- Windows delivers [keyboard input](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendinput) to the foreground. Focus can change while input is being sent. Neither version can distinguish gameplay from in-game chat or menus. Deactivate before switching tasks. Windows or a game can reject simulated input.

## Build and verification

No installer, extra runtime, network connection or administrator access is required. The Windows executable is unsigned. v2 has [automated Windows tests](docs/VERIFICATION.md). Its behavior inside the game has not been verified.

To build from source, install Tiny C Compiler 0.9.27 for Windows x64. From the repository root, run these commands with your compiler path.

```powershell
.\scripts\Build.ps1 -TccPath 'C:\Tools\tcc\tcc.exe'
.\scripts\Test.ps1 -TccPath 'C:\Tools\tcc\tcc.exe'
.\scripts\Package.ps1 -TccPath 'C:\Tools\tcc\tcc.exe'
```

[Report an issue](https://github.com/StackByteLabs/AltX/issues/new) with your version, keyboard layout, interval and steps to reproduce it.

Copyright (c) 2026 StackByteLabs. Released under the [MIT License](LICENSE).
