/* Copyright (c) 2026 StackByteLabs. SPDX-License-Identifier: MIT */
#ifndef ALTX_SETTINGS_H
#define ALTX_SETTINGS_H

#define MAX_KEYS 3
#define PAD_ENTER 0x100
#define MAX_SECONDS 359999U
#define INI_FILE L"AltX-v2.ini"
typedef struct {
    UINT seconds;
    int count;
    UINT keys[MAX_KEYS];
} Settings;

static const Settings defaults = {600, 2, {VK_LMENU, 'X', 0}};
static Settings settings, pending;
static WCHAR settingsPath[MAX_PATH];

/* Represent left and right modifiers separately and distinguish both Enters. */
static BOOL SupportedKey(UINT key)
{
    return (key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z') ||
        (key >= VK_LSHIFT && key <= VK_RMENU) ||
        (key >= VK_F1 && key <= VK_F24) ||
        (key >= VK_NUMPAD0 && key <= VK_DIVIDE && key != VK_SEPARATOR) ||
        (key >= VK_SPACE && key <= VK_DOWN) ||
        (key >= VK_OEM_1 && key <= VK_OEM_3) ||
        (key >= VK_OEM_4 && key <= VK_OEM_8) || key == VK_OEM_102 ||
        key == VK_RETURN || key == PAD_ENTER || key == VK_TAB ||
        key == VK_BACK || key == VK_INSERT || key == VK_DELETE ||
        key == VK_CAPITAL || key == VK_SCROLL || key == VK_NUMLOCK;
}

static BOOL ContainsKey(const Settings *s, UINT key)
{
    int i;
    for (i = 0; i < s->count; ++i)
        if (s->keys[i] == key) return TRUE;
    return FALSE;
}

static BOOL ValidSettings(const Settings *s)
{
    int i, j;
    BOOL alt, ctrl;
    if (!s->seconds || s->seconds > MAX_SECONDS || s->count < 1 || s->count > MAX_KEYS)
        return FALSE;
    for (i = 0; i < s->count; ++i) {
        if (!SupportedKey(s->keys[i])) return FALSE;
        for (j = 0; j < i; ++j)
            if (s->keys[i] == s->keys[j]) return FALSE;
    }
    alt = ContainsKey(s, VK_LMENU) || ContainsKey(s, VK_RMENU);
    ctrl = ContainsKey(s, VK_LCONTROL) || ContainsKey(s, VK_RCONTROL);
    if (alt && (ContainsKey(s,VK_F4) || ContainsKey(s,VK_TAB) ||
                ContainsKey(s,VK_SPACE) || (ctrl && ContainsKey(s,VK_DELETE))))
        return FALSE;
    return TRUE;
}

/* Strict integer parsing, shared by the edits and the portable settings file. */
static BOOL Number(const WCHAR **cursor, UINT *out, WCHAR separator)
{
    const WCHAR *p = *cursor;
    UINT n = 0;
    if (*p < '0' || *p > '9') return FALSE;
    while (*p >= '0' && *p <= '9') {
        if (n > MAX_SECONDS / 10) return FALSE;
        n = n * 10 + (*p++ - '0');
    }
    if (*p != separator) return FALSE;
    *out = n;
    *cursor = p + (separator != 0);
    return TRUE;
}

static BOOL ParseSettings(const WCHAR *p, Settings *out)
{
    UINT n;
    Settings s = {0};
    int i;
    if (!Number(&p, &s.seconds, ',') || !Number(&p, &n, ',') ||
        !n || n > MAX_KEYS) return FALSE;
    s.count = (int)n;
    for (i = 0; i < s.count; ++i)
        if (!Number(&p, &s.keys[i], i + 1 == s.count ? 0 : ',')) return FALSE;
    if (!ValidSettings(&s)) return FALSE;
    *out = s;
    return TRUE;
}

static void FormatSettings(const Settings *s, WCHAR *value)
{
    int i, pos = wsprintfW(value, L"%u,%d", s->seconds, s->count);
    for (i = 0; i < s->count; ++i)
        pos += wsprintfW(value + pos, L",%u", s->keys[i]);
}

static BOOL LoadSettings(void)
{
    settings = defaults;
#ifndef ALTX_TEST
    WCHAR value[64];
    DWORD len = GetModuleFileNameW(NULL, settingsPath, MAX_PATH);
    if (!len || len >= MAX_PATH) { settingsPath[0] = 0; return TRUE; }
    while (len && settingsPath[len - 1] != '\\') --len;
    if (!len || len + lstrlenW(INI_FILE) >= MAX_PATH) { settingsPath[0] = 0; return TRUE; }
    lstrcpyW(settingsPath + len, INI_FILE);
    len = GetPrivateProfileStringW(L"AltX", L"Binding", L"", value, 64, settingsPath);
    if (len) return len < 63 && ParseSettings(value, &settings);
#endif
    return TRUE;
}

static BOOL SaveSettings(void)
{
#ifdef ALTX_TEST
    return TRUE;
#else
    WCHAR value[64];
    if (!*settingsPath || !ValidSettings(&settings)) return FALSE;
    FormatSettings(&settings, value);
    return WritePrivateProfileStringW(L"AltX", L"Binding", value, settingsPath);
#endif
}
#endif
