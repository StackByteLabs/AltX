# Windows resources for AltX v1.1.2

The x64 COFF object `AltXTimer.o` embeds the original blue icon in seven sizes, the application manifest and version information. The icon group, manifest and version information each use resource ID 1. File and product versions are `1.1.2.0`.

The supplied object is ready to link with Windows TCC. The corresponding `.ico`, `.manifest`, `.rc` and `.res` files are included for other build tools. The icon preview is for visual inspection.

## Regeneration

Use Python 3 and Pillow on Windows with the Segoe UI Bold font installed. Run the following from the source directory.

```powershell
python .\assets\generate-assets.py
```

The script draws the 16, 24, 32, 48, 64, 128 and 256 pixel icons, regenerates the resource files beside the script and checks their structure. Running the app or linking the supplied object requires neither Python nor Pillow.

Copyright (c) 2026 StackByteLabs. See the [third-party notices](../THIRD_PARTY_NOTICES.txt).
