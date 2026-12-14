/* Copyright (c) 2026 StackByteLabs. SPDX-License-Identifier: MIT */
#ifndef ALTX_KEYBOARD_H
#define ALTX_KEYBOARD_H

#ifndef MAPVK_VK_TO_VSC_EX
#define MAPVK_VK_TO_VSC_EX 4
#endif

#ifndef ALTX_TEST
/* Only query the image name. No interaction with the game process or window. */
static BOOL IsGameForeground(DWORD pid)
{
    typedef BOOL (WINAPI *QueryPath)(HANDLE, DWORD, LPWSTR, PDWORD);
    QueryPath query = (QueryPath)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),
                                                "QueryFullProcessImageNameW");
    WCHAR path[1024];
    DWORD length = 1024;
    HANDLE process;
    BOOL ok;
    if (!query || !pid) return FALSE;
    process = OpenProcess(0x1000 /* PROCESS_QUERY_LIMITED_INFORMATION */, FALSE, pid);
    if (!process) return FALSE;
    ok = query(process, 0, path, &length);
    CloseHandle(process);
    if (!ok || length >= 1024) return FALSE;
    while (length && path[length - 1] != '\\') --length;
    return lstrcmpiW(path + length, L"StarCitizen.exe") == 0;
}
#endif

static UINT ScanCode(UINT key, HKL layout)
{
    UINT scan;
    if (key == PAD_ENTER) return 0xE01C;
    scan = MapVirtualKeyExW(key, MAPVK_VK_TO_VSC_EX, layout);
    /* Some layouts return just the keypad scan for the navigation block. */
    if (scan && ((key >= VK_PRIOR && key <= VK_DOWN) ||
        key == VK_INSERT || key == VK_DELETE || key == VK_NUMLOCK ||
        key == VK_RCONTROL || key == VK_RMENU || key == VK_DIVIDE))
        scan |= 0xE000;
    return scan;
}

static void KeyName(UINT key, WCHAR *name)
{
    UINT scan;
    switch (key) {
    case VK_LMENU:    lstrcpyW(name, L"Left Alt"); return;
    case VK_RMENU:    lstrcpyW(name, L"Right Alt"); return;
    case VK_LCONTROL: lstrcpyW(name, L"Left Ctrl"); return;
    case VK_RCONTROL: lstrcpyW(name, L"Right Ctrl"); return;
    case VK_LSHIFT:   lstrcpyW(name, L"Left Shift"); return;
    case VK_RSHIFT:   lstrcpyW(name, L"Right Shift"); return;
    case PAD_ENTER:   lstrcpyW(name, L"Num Enter"); return;
    }
    if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) {
        name[0] = (WCHAR)key;
        name[1] = 0;
        return;
    }
    if (key >= VK_F1 && key <= VK_F24) {
        wsprintfW(name, L"F%u", key - VK_F1 + 1);
        return;
    }
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) {
        wsprintfW(name, L"Num %u", key - VK_NUMPAD0);
        return;
    }
    scan = ScanCode(key, GetKeyboardLayout(0));
    if (!scan || !GetKeyNameTextW(((scan & 255) << 16) | (scan > 255 ? 1 << 24 : 0), name, 32))
        wsprintfW(name, L"Key %u", key);
}

static UINT RecordedKey(UINT vk, LPARAM bits)
{
    BOOL extended = (bits & (1L << 24)) != 0;
    UINT scan = (bits >> 16) & 255;
    if (vk == VK_SHIFT) return scan == 0x36 ? VK_RSHIFT : VK_LSHIFT;
    if (vk == VK_CONTROL) return extended ? VK_RCONTROL : VK_LCONTROL;
    if (vk == VK_MENU) return extended ? VK_RMENU : VK_LMENU;
    if (vk == VK_RETURN && extended) return PAD_ENTER;
    /* With Num Lock off, Windows reports keypad digits as navigation keys. */
    if (!extended && scan >= 0x47 && scan <= 0x53 &&
        ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_CLEAR ||
         vk == VK_DELETE || vk == VK_INSERT)) {
        static const UINT pad[] = {VK_NUMPAD7, VK_NUMPAD8, VK_NUMPAD9, VK_SUBTRACT,
            VK_NUMPAD4, VK_NUMPAD5, VK_NUMPAD6, VK_ADD, VK_NUMPAD1, VK_NUMPAD2,
            VK_NUMPAD3, VK_NUMPAD0, VK_DECIMAL};
        return pad[scan - 0x47];
    }
    return vk;
}

static BOOL KeyIsDown(int key)
{
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

static BOOL BoundKeyIsDown(UINT key)
{
    static const UINT aliases[10] = {VK_INSERT, VK_END, VK_DOWN, VK_NEXT,
        VK_LEFT, VK_CLEAR, VK_RIGHT, VK_HOME, VK_UP, VK_PRIOR};
    if (KeyIsDown(key == PAD_ENTER ? VK_RETURN : key)) return TRUE;
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9)
        return KeyIsDown(aliases[key - VK_NUMPAD0]);
    return key == VK_DECIMAL && KeyIsDown(VK_DELETE);
}

static void PressCombo(void)
{
    HWND foreground;
    DWORD pid = 0, threadId;
    HKL layout;
    INPUT events[2 * MAX_KEYS];
    UINT sent, total, i, down;

    if (!active) return;
    foreground = GetForegroundWindow();
    threadId = foreground ? GetWindowThreadProcessId(foreground, &pid) : 0;
    if (!threadId || pid == GetCurrentProcessId() || !IsGameForeground(pid)) {
        SetStatus(L"Skipped. Keep Star Citizen in focus for the next press.");
        return;
    }

    layout = GetKeyboardLayout(threadId);
    total = 2 * settings.count;
    ZeroMemory(events, sizeof(events));
    for (i = 0; i < (UINT)settings.count; ++i) {
        UINT scan = ScanCode(settings.keys[i], layout);
        if (!(scan & 255) || (scan > 255 && (scan >> 8) != 0xE0)) {
            ShowFailure(L"Key unavailable on this layout. Record another key.");
            return;
        }
        events[i].type = INPUT_KEYBOARD;
        events[i].ki.wScan = scan & 255;
        events[i].ki.dwFlags = KEYEVENTF_SCANCODE | (scan > 255 ? KEYEVENTF_EXTENDEDKEY : 0);
        events[i].ki.dwExtraInfo = INPUT_TAG;
        events[total - 1 - i] = events[i];
        events[total - 1 - i].ki.dwFlags |= KEYEVENTF_KEYUP;
    }
    /* Leave held keys alone and recheck focus just before the single batch. */
    if (KeyIsDown(VK_MENU) || KeyIsDown(VK_CONTROL) || KeyIsDown(VK_SHIFT) ||
        KeyIsDown(VK_LWIN) || KeyIsDown(VK_RWIN)) {
        SetStatus(L"Skipped. A modifier was held down.");
        return;
    }
    for (i = 0; i < (UINT)settings.count; ++i) {
        UINT key = settings.keys[i];
        if (BoundKeyIsDown(key)) {
            SetStatus(L"Skipped. A recorded key was held down.");
            return;
        }
    }
    if (!active || GetForegroundWindow() != foreground) {
        SetStatus(L"Skipped. Keyboard focus changed.");
        return;
    }
    sent = SendInput(total, events, sizeof(INPUT));
    if (sent != total) {
        /* A partial batch leaves just a prefix held. Its reverse releases
           are already the final entries in the original event buffer. */
        down = sent <= (UINT)settings.count ? sent : total - sent;
        if (down && SendInput(down, events + total - down, sizeof(INPUT)) != down)
            ShowFailure(L"Tap each recorded key to release it, then try again.");
        else
            ShowFailure(L"Windows blocked input. Check focus and try again.");
        return;
    }
    SetStatus(L"Shortcut sent. Keep Star Citizen in focus.");
}
#endif
