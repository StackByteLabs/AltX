/* Copyright (c) 2026 StackByteLabs. SPDX-License-Identifier: MIT */
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "Settings.h"

#ifndef MAPVK_VK_TO_VSC
#define MAPVK_VK_TO_VSC 0
#endif
#define APP_CLASS L"AltXTimer.MainWindow.1"
#define APP_NAME L"AltX Anti-AFK"
#define APP_VERSION L"v2"
#define ID_ACTIVATE 101
#define ID_DEACTIVATE 102
#define ID_RECORD 103
#define ID_RESET 104
#define ID_HOURS 105
#define ID_MINUTES 106
#define ID_SECONDS 107
#define ID_HEADER 201
#define ID_VERSION 202
#define ID_MUTED 203
#define ID_KEY_LABEL 204
#define ID_READOUT 205
#define ID_TIME_LABEL 206
#define ID_UNIT 207
#define TIMER_START 1
#define TIMER_REPEAT 2
#define START_MS 10000U
#define INPUT_TAG ((ULONG_PTR)0x41585431)

#define COLOR_SPACE RGB(8, 14, 25)
#define COLOR_PANEL RGB(16, 29, 46)
#define COLOR_CYAN RGB(67, 199, 255)
#define COLOR_TEXT RGB(234, 245, 255)
#define COLOR_MUTED RGB(155, 181, 203)
#define COLOR_BORDER RGB(37, 71, 96)
#define READY L"First press after 10 seconds. Keep Star Citizen focused."

static HWND mainWindow, activateButton, deactivateButton, statusLabel;
static HWND recordButton, resetButton, keyReadout, hoursEdit, minutesEdit, secondsEdit;
static HFONT bodyFont, headingFont, monoFont, keyFont, chordFont, fineFont, buttonFont;
static HBRUSH background, panelBrush, activateBrush, pressedBrush, disabledBrush;
static HPEN borderPen, accentPen, mutedPen;
static HICON largeIcon, smallIcon;
static BOOL active, recording, starting;

static void StopTimer(void)
{
    active = starting = FALSE;
    KillTimer(mainWindow, TIMER_START);
    KillTimer(mainWindow, TIMER_REPEAT);
}

static void SetStatus(const WCHAR *message)
{
    SetWindowTextW(statusLabel, message);
}

static void LockControls(void)
{
    BOOL edit = !active && !recording;
    EnableWindow(activateButton, edit);
    EnableWindow(resetButton, edit);
    EnableWindow(recordButton, !active);
    EnableWindow(hoursEdit, edit);
    EnableWindow(minutesEdit, edit);
    EnableWindow(secondsEdit, edit);
    SetWindowTextW(deactivateButton, active ? L"Deactivate" : L"Close");
    SetWindowTextW(recordButton, recording ? L"Cancel" : L"Record keys");
    InvalidateRect(mainWindow, NULL, FALSE);
}

static void ShowFailure(const WCHAR *message)
{
    StopTimer();
    SetWindowTextW(mainWindow, APP_NAME L" " APP_VERSION);
    LockControls();
    ShowWindow(mainWindow, SW_RESTORE);
    SetStatus(message);
}

#include "Keyboard.h"

static BOOL ReadPart(HWND edit, UINT max, UINT *out)
{
    WCHAR text[4];
    const WCHAR *p = text;
    int len = GetWindowTextW(edit, text, 4);
    return len > 0 && len <= 2 && Number(&p, out, 0) && *out <= max;
}

static BOOL ReadInterval(UINT *seconds)
{
    UINT h, m, s;
    if (!ReadPart(hoursEdit, 99, &h) || !ReadPart(minutesEdit, 59, &m) ||
        !ReadPart(secondsEdit, 59, &s)) return FALSE;
    *seconds = h * 3600 + m * 60 + s;
    return *seconds != 0;
}

static void DisplayKeys(const Settings *binding)
{
    WCHAR label[112] = {0}, name[32];
    int i, len;
    for (i = 0; i < binding->count; ++i) {
        if (i) lstrcatW(label, L" + ");
        KeyName(binding->keys[i], name);
        lstrcatW(label, name);
    }
    if (!binding->count) lstrcpyW(label, L"Press 1 to 3 keys together");
    len = lstrlenW(label);
    SendMessageW(keyReadout, WM_SETFONT, (WPARAM)(len > 33 ? fineFont :
        len > 28 ? buttonFont : len > 16 ? chordFont : keyFont), FALSE);
    SetWindowTextW(keyReadout, label);
}

static void WritePart(HWND edit, UINT value)
{
    WCHAR text[12];
    wsprintfW(text, L"%02u", value);
    SetWindowTextW(edit, text);
}

static void RenderSettings(void)
{
    DisplayKeys(&settings);
    WritePart(hoursEdit, settings.seconds / 3600);
    WritePart(minutesEdit, (settings.seconds / 60) % 60);
    WritePart(secondsEdit, settings.seconds % 60);
}

static void FinishRecording(const WCHAR *status)
{
    recording = FALSE;
    DisplayKeys(&settings);
    LockControls();
    SetStatus(status);
}

/* Only consume keyboard messages addressed to this app during an explicit
   capture. Commit on the first release so a sequence cannot become a chord. */
static BOOL HandleRecording(UINT message, WPARAM wParam, LPARAM lParam)
{
    static LONG leftCtrlTime;
    UINT key;
    BOOL up = message == WM_KEYUP || message == WM_SYSKEYUP;
    if (!recording || (!up && message != WM_KEYDOWN && message != WM_SYSKEYDOWN))
        return FALSE;
    key = RecordedKey((UINT)wParam, lParam);
    if (up) {
        if (ContainsKey(&pending, key)) {
            settings = pending;
            FinishRecording(READY);
        }
        return TRUE;
    }
    if (key == VK_ESCAPE) {
        FinishRecording(L"Recording cancelled. Your shortcut is unchanged.");
        return TRUE;
    }
    if ((lParam & (1L << 30)) || ContainsKey(&pending, key)) return TRUE;
    /* On AltGr layouts Windows prefixes Right Alt with a synthetic
       Left Ctrl down in the same keyboard message time slot. */
    if (key == VK_LCONTROL) leftCtrlTime = GetMessageTime();
    if (key == VK_RMENU && pending.count && pending.keys[pending.count - 1] == VK_LCONTROL &&
        leftCtrlTime == GetMessageTime())
        --pending.count;
    if (pending.count == MAX_KEYS) {
        FinishRecording(L"Use up to three keys. Your shortcut is unchanged.");
        return TRUE;
    }
    pending.keys[pending.count++] = key;
    if (!ValidSettings(&pending)) {
        FinishRecording(L"Unsupported shortcut. Record a different combination.");
        return TRUE;
    }
    DisplayKeys(&pending);
    SetStatus(L"Release to save this shortcut, or press Esc to cancel.");
    return TRUE;
}

static void ActivateTimer(void)
{
    UINT interval;
    if (active || recording) return;
    if (!ReadInterval(&interval)) {
        SetStatus(L"Enter 00 to 99 hours and 00 to 59 minutes and seconds. Use at least 1 second.");
        return;
    }
    settings.seconds = interval;
    if (!ValidSettings(&settings)) {
        SetStatus(L"Record one to three supported keys.");
        return;
    }
    RenderSettings();
    if (!SaveSettings()) {
        /* Read-only folders must not silently prevent the timer from working. */
        static BOOL acknowledged;
        if (!acknowledged) {
            acknowledged = TRUE;
            SetStatus(L"Cannot save in this folder. Click Activate again to run once.");
            return;
        }
    }
    active = starting = TRUE;
    if (!SetTimer(mainWindow, TIMER_START, START_MS, NULL)) {
        ShowFailure(L"Could not start the timer. Try again.");
        return;
    }
    LockControls();
    SetWindowTextW(mainWindow, APP_NAME L" " APP_VERSION L" - Active");
    SetStatus(L"Active. First press in 10 seconds. Focus Star Citizen.");
    SetFocus(deactivateButton);
    ShowWindow(mainWindow, SW_MINIMIZE);
}

static HWND AddControl(HWND parent, const WCHAR *className, const WCHAR *text,
                       DWORD style, int x, int y, int w, int h, int id, HFONT font)
{
    HWND control = CreateWindowExW(0, className, text, WS_CHILD | WS_VISIBLE | style,
        x, y, w, h, parent, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(control, WM_SETFONT, (WPARAM)font, TRUE);
    return control;
}

static HWND AddTime(HWND window, int x, int id, const WCHAR *unit)
{
    HWND edit;
    AddControl(window, L"STATIC", unit, SS_NOPREFIX, x + 72, 235, 44, 21, ID_UNIT, bodyFont);
    edit = AddControl(window, L"EDIT", L"00", ES_NUMBER | ES_CENTER | WS_TABSTOP,
        x, 229, 60, 30, id, keyFont);
    SendMessageW(edit, EM_SETLIMITTEXT, 2, 0);
    return edit;
}

static void DrawBox(HDC dc, HBRUSH fill, HPEN pen, int x, int y, int w, int h)
{
    SelectObject(dc, pen);
    SelectObject(dc, fill);
    Rectangle(dc, x, y, x + w, y + h);
}

static void DrawField(HDC dc, HWND edit, int x)
{
    DrawBox(dc, background, edit == GetFocus() ? accentPen : mutedPen, x - 1, 221, 62, 42);
}

static void PaintInterface(HWND window, HDC dc)
{
    int saved = SaveDC(dc);
    RECT client;
    GetClientRect(window, &client);
    FillRect(dc, &client, background);
    DrawBox(dc, panelBrush, borderPen, 22, 87, 460, 193);
    SelectObject(dc, borderPen);
    MoveToEx(dc, 41, 183, NULL);
    LineTo(dc, 463, 183);
    SelectObject(dc, accentPen);
    MoveToEx(dc, 22, 99, NULL);
    LineTo(dc, 22, 171);
    DrawField(dc, hoursEdit, 42);
    DrawField(dc, minutesEdit, 175);
    DrawField(dc, secondsEdit, 320);
    DrawBox(dc, activateBrush, borderPen, 429, 31, 53, 32);
    DrawBox(dc, active || recording ? activateBrush : panelBrush,
        active || recording ? accentPen : mutedPen, 23, 300, 10, 10);
    RestoreDC(dc, saved);
}

static LRESULT DrawButton(const DRAWITEMSTRUCT *item)
{
    HDC dc = item->hDC;
    RECT bounds = item->rcItem, textBounds = item->rcItem;
    BOOL primary = item->CtlID == ID_ACTIVATE;
    BOOL reset = item->CtlID == ID_RESET;
    BOOL disabled = (item->itemState & ODS_DISABLED) != 0;
    BOOL pressed = (item->itemState & ODS_SELECTED) != 0;
    BOOL focused = (item->itemState & ODS_FOCUS) != 0;
    HBRUSH fill = reset ? background : disabled ? disabledBrush :
        (pressed ? pressedBrush : (primary ? activateBrush : panelBrush));
    WCHAR label[32];
    int saved = SaveDC(dc);
    FillRect(dc, &bounds, fill);
    SelectObject(dc, disabled ? borderPen : (primary || focused ? accentPen : mutedPen));
    SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    if (!reset) Rectangle(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
    if (focused && !disabled && !(item->itemState & ODS_NOFOCUSRECT)) {
        RECT focus = bounds;
        InflateRect(&focus, -4, -4);
        DrawFocusRect(dc, &focus);
    }
    if (pressed) OffsetRect(&textBounds, 1, 1);
    GetWindowTextW(item->hwndItem, label, 32);
    SelectObject(dc, reset ? fineFont : buttonFont);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, disabled ? RGB(106, 130, 149) :
        reset ? COLOR_CYAN : (primary && !pressed ? COLOR_SPACE : COLOR_TEXT));
    DrawTextW(dc, label, -1, &textBounds,
        (reset ? DT_LEFT : DT_CENTER) | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RestoreDC(dc, saved);
    return TRUE;
}

static BOOL CreateControls(HWND window)
{
    BOOL loaded = LoadSettings();
    mainWindow = window;
    AddControl(window, L"STATIC", L"STAR CITIZEN  /  KEY TIMER", SS_NOPREFIX,
        22, 17, 350, 16, ID_HEADER, monoFont);
    AddControl(window, L"STATIC", APP_NAME, SS_NOPREFIX, 21, 33, 373, 42, 0, headingFont);
    AddControl(window, L"STATIC", APP_VERSION, SS_CENTER | SS_NOPREFIX,
        431, 36, 49, 23, ID_VERSION, buttonFont);
    AddControl(window, L"STATIC", L"SHORTCUT", SS_NOPREFIX,
        41, 104, 210, 16, ID_KEY_LABEL, monoFont);
    keyReadout = AddControl(window, L"STATIC", L"", SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS,
        40, 125, 287, 42, ID_READOUT, keyFont);
    recordButton = AddControl(window, L"BUTTON", L"Record keys", WS_TABSTOP | BS_OWNERDRAW,
        338, 121, 124, 42, ID_RECORD, buttonFont);
    AddControl(window, L"STATIC", L"REPEAT EVERY", SS_NOPREFIX,
        41, 197, 200, 17, ID_TIME_LABEL, monoFont);
    hoursEdit = AddTime(window, 42, ID_HOURS, L"hours");
    minutesEdit = AddTime(window, 175, ID_MINUTES, L"min");
    secondsEdit = AddTime(window, 320, ID_SECONDS, L"sec");
    statusLabel = AddControl(window, L"STATIC", READY, SS_NOPREFIX,
        43, 295, 440, 39, 0, bodyFont);
    activateButton = AddControl(window, L"BUTTON", L"Activate", WS_TABSTOP | BS_OWNERDRAW,
        22, 343, 268, 46, ID_ACTIVATE, buttonFont);
    deactivateButton = AddControl(window, L"BUTTON", L"Close", WS_TABSTOP | BS_OWNERDRAW,
        304, 343, 178, 46, ID_DEACTIVATE, buttonFont);
    resetButton = AddControl(window, L"BUTTON", L"Restore defaults", WS_TABSTOP | BS_OWNERDRAW,
        22, 398, 110, 26, ID_RESET, fineFont);
    AddControl(window, L"STATIC", L"Custom timer", SS_RIGHT | SS_NOPREFIX,
        290, 402, 192, 22, ID_MUTED, fineFont);
    if (!hoursEdit || !minutesEdit || !secondsEdit || !activateButton || !deactivateButton ||
        !resetButton || !recordButton || !keyReadout || !statusLabel) return FALSE;
    RenderSettings();
    if (!loaded) SetStatus(L"Invalid saved settings. Restored Left Alt + X every 10 minutes.");
    SetFocus(activateButton);
    return TRUE;
}

static LRESULT Command(HWND window, int id, int event)
{
    if (id >= ID_HOURS && id <= ID_SECONDS) {
        if (event == EN_SETFOCUS || event == EN_KILLFOCUS) {
            if (event == EN_SETFOCUS)
                PostMessageW(GetDlgItem(window, id), EM_SETSEL, 0, -1);
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    }
    if (event != BN_CLICKED) return 0;
    if (id == ID_DEACTIVATE) {
        SendMessageW(window, WM_CLOSE, 0, 0);
    } else if (id == ID_ACTIVATE) {
        ActivateTimer();
    } else if (id == ID_RESET && !active && !recording) {
        settings = defaults;
        RenderSettings();
        SetStatus(READY);
    } else if (id == ID_RECORD && !active) {
        if (recording) {
            FinishRecording(L"Recording cancelled. Your shortcut is unchanged.");
        } else {
            recording = TRUE;
            ZeroMemory(&pending, sizeof(pending));
            pending.seconds = settings.seconds;
            SetFocus(recordButton);
            LockControls();
            DisplayKeys(&pending);
            SetStatus(L"Hold the keys together, then release. Esc cancels.");
        }
    }
    return 0;
}

static void ApplyDarkFrame(HWND window)
{
    HMODULE library = LoadLibraryW(L"dwmapi.dll");
    HRESULT (WINAPI *setAttribute)(HWND, DWORD, LPCVOID, DWORD);
    BOOL enabled = TRUE;
    if (!library) return;
    setAttribute = (void *)GetProcAddress(library, "DwmSetWindowAttribute");
    if (setAttribute) {
        /* Older Windows builds simply retain their standard title bar. */
        setAttribute(window, 20, &enabled, sizeof(enabled));
    }
    FreeLibrary(library);
}

static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_CREATE:
        return CreateControls(window) ? 0 : -1;
    case WM_COMMAND:
        return Command(window, LOWORD(wParam), HIWORD(wParam));
    case WM_ACTIVATEAPP:
        if (!wParam && recording) FinishRecording(L"Recording cancelled. Your shortcut is unchanged.");
        break;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        PaintInterface(window, dc);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_PRINTCLIENT:
        PaintInterface(window, (HDC)wParam);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_DRAWITEM:
        if (((const DRAWITEMSTRUCT *)lParam)->CtlType == ODT_BUTTON)
            return DrawButton((const DRAWITEMSTRUCT *)lParam);
        break;
    case WM_TIMER:
        if (!active) return 0;
        if (wParam == TIMER_START && starting) {
            starting = FALSE;
            KillTimer(window, TIMER_START);
            if (!SetTimer(window, TIMER_REPEAT, settings.seconds * 1000U, NULL)) {
                ShowFailure(L"Could not start the repeat timer. Try again.");
                return 0;
            }
            PressCombo();
        } else if (wParam == TIMER_REPEAT && !starting) {
            PressCombo();
        }
        return 0;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        int id = GetDlgCtrlID((HWND)lParam);
        BOOL inPanel = id >= ID_KEY_LABEL && id <= ID_UNIT;
        BOOL badge = id == ID_VERSION;
        COLORREF color = COLOR_TEXT;
        if (id == ID_HEADER || id == ID_KEY_LABEL || id == ID_TIME_LABEL) color = COLOR_CYAN;
        else if (id == ID_MUTED || id == ID_UNIT) color = COLOR_MUTED;
        else if (badge) color = COLOR_SPACE;
        SetTextColor((HDC)wParam, color);
        SetBkColor((HDC)wParam, badge ? COLOR_CYAN : inPanel ? COLOR_PANEL : COLOR_SPACE);
        return (LRESULT)(badge ? activateBrush : inPanel ? panelBrush : background);
    }
    case WM_QUERYENDSESSION:
        return TRUE;
    case WM_ENDSESSION:
        if (!wParam) return 0;
        /* Intentional fallthrough to the same cleanup as a normal close. */
    case WM_CLOSE:
        StopTimer();
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        StopTimer();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous,
                   LPSTR commandLine, int showCommand)
{
    HANDLE singleton;
    WNDCLASSEXW windowClass;
    RECT bounds = {0, 0, 504, 435};
    MSG message;
    int result;
    DWORD windowStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;

    singleton = CreateMutexW(NULL, FALSE, L"Local\\AltXTimer.FourMinute.1");
    if (!singleton) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(APP_CLASS, NULL);
        if (existing) {
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        CloseHandle(singleton);
        return 0;
    }

    /* Use the shell's default identity so normal Explorer pins group correctly. */
    background = CreateSolidBrush(COLOR_SPACE);
    panelBrush = CreateSolidBrush(COLOR_PANEL);
    activateBrush = CreateSolidBrush(COLOR_CYAN);
    pressedBrush = CreateSolidBrush(RGB(19, 78, 111));
    disabledBrush = CreateSolidBrush(RGB(15, 25, 38));
    borderPen = CreatePen(PS_SOLID, 1, COLOR_BORDER);
    accentPen = CreatePen(PS_SOLID, 1, COLOR_CYAN);
    mutedPen = CreatePen(PS_SOLID, 1, RGB(69, 108, 139));
    bodyFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    headingFont = CreateFontW(-30, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    monoFont = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
    chordFont = CreateFontW(-19, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    keyFont = CreateFontW(-24, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
    fineFont = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    buttonFont = CreateFontW(-15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    largeIcon = (HICON)LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    smallIcon = (HICON)LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);

    ZeroMemory(&windowClass, sizeof(windowClass));
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(NULL, IDC_ARROW);
    windowClass.hbrBackground = background;
    windowClass.hIcon = largeIcon;
    windowClass.hIconSm = smallIcon;
    windowClass.lpszClassName = APP_CLASS;
    if (!RegisterClassExW(&windowClass)) return 1;
    AdjustWindowRectEx(&bounds, windowStyle, FALSE, 0);
    mainWindow = CreateWindowExW(0, APP_CLASS, APP_NAME L" " APP_VERSION, windowStyle,
        CW_USEDEFAULT, CW_USEDEFAULT, bounds.right - bounds.left,
        bounds.bottom - bounds.top, NULL, NULL, instance, NULL);
    if (!mainWindow) return 1;
    ApplyDarkFrame(mainWindow);
    ShowWindow(mainWindow, showCommand);
    UpdateWindow(mainWindow);

    /* GetMessage sleeps until work arrives. No polling or inactive timer. */
    while ((result = GetMessageW(&message, NULL, 0, 0)) > 0) {
        if (HandleRecording(message.message, message.wParam, message.lParam))
            continue;
        if (message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE) {
            SendMessageW(mainWindow, WM_CLOSE, 0, 0);
        } else if (message.message == WM_KEYDOWN && message.wParam == VK_RETURN) {
            HWND focused = GetFocus();
            if (focused != activateButton && focused != deactivateButton &&
                focused != recordButton && focused != resetButton)
                focused = active ? deactivateButton : activateButton;
            if (IsWindowEnabled(focused))
                SendMessageW(focused, BM_CLICK, 0, 0);
        } else if (!IsDialogMessageW(mainWindow, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (smallIcon) DestroyIcon(smallIcon);
    if (largeIcon) DestroyIcon(largeIcon);
    DeleteObject(bodyFont);
    DeleteObject(headingFont);
    DeleteObject(monoFont);
    DeleteObject(keyFont);
    DeleteObject(chordFont);
    DeleteObject(fineFont);
    DeleteObject(buttonFont);
    DeleteObject(background);
    DeleteObject(panelBrush);
    DeleteObject(activateBrush);
    DeleteObject(pressedBrush);
    DeleteObject(disabledBrush);
    DeleteObject(borderPen);
    DeleteObject(accentPen);
    DeleteObject(mutedPen);
    CloseHandle(singleton);
    return result == -1 ? 1 : 0;
}
