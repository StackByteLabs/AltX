# AltX Anti-AFK Windows resources

Created by StackByteLabs. Copyright (c) 2026 StackByteLabs.

`AltXTimer.o` is an x64 COFF object for linking with Windows TCC. It embeds:

- Icon group ID 1 has 17 gold v2 icons, from 16 to 256 pixels.
- Manifest ID 1 with ordinary user privileges, Common Controls v6 and DPI awareness.
- Version information ID 1 for AltX Anti-AFK, with file and product version `2.0.0.0` and StackByteLabs attribution.

The matching `.ico`, `.manifest`, `.rc` and `.res` files are included. Windows TCC requires the COFF `.o` file; it does not accept the raw `.res` format. Conventional Microsoft RC or MinGW windres builds can use `AltXTimer.rc`.

To regenerate these files on Windows, use Python 3, then run:

```powershell
python .\assets\generate-assets.py
```

The script reads the supplied gold AltXTimer.ico and packs its native sizes into the resource files. The build uses the included COFF object. The preview is for visual reference only.

The resource layout follows Microsoft's [Win32 resource format](https://learn.microsoft.com/en-us/windows/win32/menurc/resource-file-formats), [PE/COFF specification](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format), and [VERSIONINFO documentation](https://learn.microsoft.com/en-us/windows/win32/menurc/versioninfo-resource).
