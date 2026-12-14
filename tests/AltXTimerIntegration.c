/* Copyright (c) 2026 StackByteLabs. SPDX-License-Identifier: MIT */
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

/* Keep real Windows timers and controls. Never type, focus, or show anything. */
static UINT WINAPI FakeSendInput(UINT count, LPINPUT inputs, int size);
static HWND WINAPI FakeGetForegroundWindow(void);
static SHORT WINAPI FakeGetAsyncKeyState(int key);
static BOOL WINAPI FakeShowWindow(HWND window, int command);
static HWND WINAPI FakeSetFocus(HWND window);
static BOOL FakeIsGameForeground(DWORD pid);
static UINT_PTR WINAPI ObserveTimer(HWND window, UINT_PTR id, UINT ms, TIMERPROC callback);

#define ALTX_TEST
#define WinMain UtilityWinMain
#define SendInput FakeSendInput
#define GetForegroundWindow FakeGetForegroundWindow
#define GetAsyncKeyState FakeGetAsyncKeyState
#define ShowWindow FakeShowWindow
#define SetFocus FakeSetFocus
#define IsGameForeground(pid) FakeIsGameForeground(pid)
#define SetTimer ObserveTimer
#include "../src/AltXTimer.c"
#undef SetTimer
#undef IsGameForeground
#undef WinMain
#undef SendInput
#undef GetForegroundWindow
#undef GetAsyncKeyState
#undef ShowWindow
#undef SetFocus

#ifndef MAPVK_VK_TO_VSC
#define MAPVK_VK_TO_VSC 0
#endif

#define WATCHDOG_TIMER 99
static int failures, inputCalls, completeCombos, partialReturn, failCleanup;
static Settings expected;
static HWND foregroundWindow;
static BOOL gameFocused, loseFocus;
static int heldKey;
static UINT startupMs, repeatMs;
static BOOL timedRun;
static DWORD activationTick, firstTick, secondTick;
static UINT observedTimers[8];
static int observedTimerCount;

static void Check(int condition, const char *description)
{
    if (!condition) {
        ++failures;
        printf("FAIL: %s\n", description);
    }
}

static void CheckEvent(const INPUT *input, UINT key, BOOL release)
{
    DWORD tid = GetWindowThreadProcessId(GetDesktopWindow(), NULL);
    UINT vk = key == PAD_ENTER ? VK_RETURN : key;
    WORD scan = (WORD)MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC, GetKeyboardLayout(tid));
    DWORD flags = KEYEVENTF_SCANCODE | (release ? KEYEVENTF_KEYUP : 0);
    if (key == VK_RIGHT || key == VK_RCONTROL || key == PAD_ENTER ||
        key == VK_DELETE || key == VK_HOME || key == VK_DIVIDE) flags |= KEYEVENTF_EXTENDEDKEY;
    Check(input->type == INPUT_KEYBOARD, "keyboard event type");
    Check(input->ki.wVk == 0, "scan-code event has no virtual-key override");
    Check(scan != 0 && input->ki.wScan == scan, "expected scan code in key order");
    if (input->ki.dwFlags != flags)
        printf("Key 0x%X scan 0x%X expected flags 0x%lX but got 0x%lX.\n",
               key, scan, (unsigned long)flags, (unsigned long)input->ki.dwFlags);
    Check(input->ki.dwFlags == flags, "exact extended-key and release flags");
    Check(input->ki.dwExtraInfo == INPUT_TAG, "production event tag");
    Check(input->ki.time == 0, "system-generated input timestamp");
}

static UINT WINAPI FakeSendInput(UINT count, LPINPUT inputs, int size)
{
    int i, keys = expected.count;
    ++inputCalls;
    Check(size == sizeof(INPUT), "correct SendInput structure size");
    if (partialReturn >= 0 && inputCalls > 1) {
        /* Only the prefix of keys still down may be released, in reverse order. */
        int pending = partialReturn < keys ? partialReturn : 2 * keys - partialReturn;
        Check(inputCalls == 2 && count == (UINT)pending, "exact partial cleanup length");
        for (i = 0; i < pending && i < (int)count; ++i)
            CheckEvent(&inputs[i], expected.keys[pending - i - 1], TRUE);
        return failCleanup ? 0 : count;
    }

    Check(count == (UINT)(2 * keys), "one down and one up event per selected key");
    if (count != (UINT)(2 * keys)) return 0;
    for (i = 0; i < keys; ++i) {
        CheckEvent(&inputs[i], expected.keys[i], FALSE);
        CheckEvent(&inputs[count - i - 1], expected.keys[i], TRUE);
    }
    if (partialReturn >= 0) return (UINT)partialReturn;
    ++completeCombos;
    if (timedRun) {
        if (completeCombos == 1) firstTick = GetTickCount();
        else if (completeCombos == 2) secondTick = GetTickCount();
    }
    return count;
}

static HWND WINAPI FakeGetForegroundWindow(void) { return foregroundWindow; }
static BOOL FakeIsGameForeground(DWORD pid)
{
    if (loseFocus) foregroundWindow = NULL;
    return pid != 0 && gameFocused;
}
static SHORT WINAPI FakeGetAsyncKeyState(int key) { return key == heldKey ? (SHORT)0x8000 : 0; }
static BOOL WINAPI FakeShowWindow(HWND window, int command)
{ (void)window; (void)command; return FALSE; }
static HWND WINAPI FakeSetFocus(HWND window) { (void)window; return NULL; }

static UINT_PTR WINAPI ObserveTimer(HWND window, UINT_PTR id, UINT ms, TIMERPROC callback)
{
    if (id == TIMER_START) startupMs = ms;
    if (id == TIMER_REPEAT) repeatMs = ms;
    return SetTimer(window, id, ms, callback);
}

static LRESULT CALLBACK TestHostProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_TIMER && wParam == WATCHDOG_TIMER) {
        Check(0, "timed run finished before its watchdog");
        KillTimer(window, WATCHDOG_TIMER);
        return WindowProc(window, WM_CLOSE, 0, 0);
    }
    if (message == WM_TIMER && timedRun && observedTimerCount < 8)
        observedTimers[observedTimerCount++] = (UINT)wParam;
    return WindowProc(window, message, wParam, lParam);
}

static void ResetRecorder(void)
{
    inputCalls = completeCombos = failCleanup = 0;
    partialReturn = -1;
    startupMs = repeatMs = 0;
    foregroundWindow = GetDesktopWindow();
    gameFocused = TRUE;
    loseFocus = FALSE;
    heldKey = 0;
}

static void Configure(UINT seconds, UINT first, UINT second, UINT third)
{
    ResetRecorder();
    expected.seconds = seconds;
    expected.count = third ? 3 : (second ? 2 : 1);
    expected.keys[0] = first;
    expected.keys[1] = second;
    expected.keys[2] = third;
    settings = expected;
    Check(ValidSettings(&settings), "supported key combination and interval");
    RenderSettings();
}

static void CheckInterval(const WCHAR *hours, const WCHAR *minutes, const WCHAR *seconds, UINT total)
{
    UINT actual = 0;
    SetWindowTextW(hoursEdit, hours);
    SetWindowTextW(minutesEdit, minutes);
    SetWindowTextW(secondsEdit, seconds);
    if (total)
        Check(ReadInterval(&actual) && actual == total, "interval fields parse to expected seconds");
    else
        Check(!ReadInterval(&actual), "invalid interval rejected");
}

static void CheckConfiguration(void)
{
    Settings invalid;
    UINT seconds = 0;
    Check(!active && settings.seconds == 600 && settings.count == 2 &&
          settings.keys[0] == VK_LMENU && settings.keys[1] == 'X',
          "fresh startup is stopped with Left Alt + X every ten minutes");
    Check(ReadInterval(&seconds) && seconds == 600, "default interval shown in controls");
    CheckInterval(L"00", L"00", L"01", 1);
    CheckInterval(L"0", L"5", L"0", 300);
    CheckInterval(L"01", L"02", L"03", 3723);
    CheckInterval(L"99", L"59", L"59", 359999);
    CheckInterval(L"00", L"60", L"00", 0);
    CheckInterval(L"01", L"00", L"60", 0);
    CheckInterval(L"12", L"1x", L"00", 0);
    CheckInterval(L"00", L"00", L"00", 0);
    WindowProc(mainWindow, WM_COMMAND, MAKEWPARAM(ID_ACTIVATE, BN_CLICKED), 0);
    Check(!active && !startupMs && !inputCalls, "zero interval cannot arm a timer");
    invalid = settings;
    invalid.seconds = 0;
    Check(!ValidSettings(&invalid), "zero repeat interval");
    invalid.seconds = 360000;
    Check(!ValidSettings(&invalid), "oversized repeat interval");
    invalid.seconds = 300;
    invalid.count = 0;
    Check(!ValidSettings(&invalid), "empty binding");
    invalid.count = 4;
    Check(!ValidSettings(&invalid), "more than three keys");
    invalid.count = 2;
    invalid.keys[0] = invalid.keys[1] = 'X';
    Check(!ValidSettings(&invalid), "duplicate key");
    invalid.keys[0] = VK_LMENU;
    invalid.keys[1] = VK_F4;
    Check(!ValidSettings(&invalid), "Alt + F4 rejected");
    invalid.keys[0] = VK_LWIN;
    invalid.keys[1] = 'L';
    Check(!ValidSettings(&invalid), "Windows shortcuts rejected");
}

static void CheckStorage(void)
{
    const WCHAR *invalid[] = {
        L"", L"0,1,65", L"4294967297,1,65", L"-1,1,65", L"300,0,65", L"300,1",
        L"300,1,65,", L"300,2,65", L"300,1,65,66", L"300,1,65x", L"300,1,0",
        L"300,4,65,66,67,68", L"300,2,65,65", L"300,2,164,115"
    };
    int i;
    WCHAR value[64];
    Settings result;
    Configure(300, VK_LSHIFT, VK_LCONTROL, 'A');
    FormatSettings(&settings, value);
    Check(wcscmp(value, L"300,3,160,162,65") == 0, "portable settings representation");
    Check(ParseSettings(value, &result) && result.seconds == 300 && result.count == 3 &&
          result.keys[0] == VK_LSHIFT && result.keys[1] == VK_LCONTROL && result.keys[2] == 'A',
          "three-key binding survives storage round trip");
    Check(ParseSettings(L"359999,1,256", &result) && result.seconds == 359999 &&
          result.count == 1 && result.keys[0] == PAD_ENTER, "numpad Enter survives storage");
    for (i = 0; i < (int)(sizeof(invalid) / sizeof(*invalid)); ++i) {
        result = defaults;
        Check(!ParseSettings(invalid[i], &result), "malformed settings rejected");
        Check(result.seconds == 600 && result.count == 2 && result.keys[0] == VK_LMENU &&
              result.keys[1] == 'X', "failed parse leaves defaults intact");
    }
}

static void BeginRecording(void)
{
    WindowProc(mainWindow, WM_COMMAND, MAKEWPARAM(ID_RECORD, BN_CLICKED), 0);
    Check(recording && !active, "recording enabled while stopped");
}

/* Pass messages directly to the recorder, never to the desktop input queue. */
static void RecordEvent(UINT message, UINT key, DWORD extra)
{
    DWORD bits = 1 | (MapVirtualKeyW(key, MAPVK_VK_TO_VSC) << 16) | extra;
    if (message == WM_KEYUP || message == WM_SYSKEYUP) bits |= 0xC0000000U;
    if (recording) HandleRecording(message, key, (LPARAM)bits);
}

static void CheckRecorder(void)
{
    Check(RecordedKey(VK_SHIFT, 0x00360001) == VK_RSHIFT, "right Shift scan code");
    Check(RecordedKey(VK_CONTROL, 0x011D0001) == VK_RCONTROL, "right Ctrl scan code");
    Check(RecordedKey(VK_MENU, 0x01380001) == VK_RMENU, "right Alt scan code");
    Check(RecordedKey(VK_LEFT, 0x004B0001) == VK_NUMPAD4, "Num Lock off maps to numpad 4");
    Check(RecordedKey(VK_LEFT, 0x014B0001) == VK_LEFT, "extended arrow stays distinct");
    Configure(300, VK_LMENU, 'X', 0);
    BeginRecording();
    RecordEvent(WM_KEYDOWN, VK_SHIFT, 0);
    RecordEvent(WM_KEYDOWN, VK_CONTROL, 0);
    RecordEvent(WM_KEYDOWN, 'A', 0);
    RecordEvent(WM_KEYDOWN, 'A', 1U << 30);
    Check(recording, "held key repeat ignored");
    RecordEvent(WM_KEYUP, 'A', 0);
    Check(!recording && settings.count == 3 && settings.keys[0] == VK_LSHIFT &&
          settings.keys[1] == VK_LCONTROL && settings.keys[2] == 'A',
          "first release commits Shift + Ctrl + A");
    BeginRecording();
    RecordEvent(WM_SYSKEYDOWN, VK_MENU, 0);
    RecordEvent(WM_SYSKEYDOWN, 'X', 1U << 29);
    RecordEvent(WM_SYSKEYUP, 'X', 1U << 29);
    Check(!recording && settings.count == 2 && settings.keys[0] == VK_LMENU &&
          settings.keys[1] == 'X', "system messages record Left Alt + X");
    /* Test dispatch stays within one Windows message timestamp. */
    BeginRecording();
    RecordEvent(WM_KEYDOWN, VK_SHIFT, 0);
    RecordEvent(WM_KEYDOWN, VK_CONTROL, 0);
    RecordEvent(WM_SYSKEYDOWN, VK_MENU, 1U << 24);
    RecordEvent(WM_KEYDOWN, 'A', 0);
    RecordEvent(WM_KEYUP, 'A', 0);
    Check(!recording && settings.count == 3 && settings.keys[0] == VK_LSHIFT &&
          settings.keys[1] == VK_RMENU && settings.keys[2] == 'A',
          "AltGr synthetic Ctrl does not consume an extra slot");
    BeginRecording();
    RecordEvent(WM_KEYDOWN, VK_RETURN, 1U << 24);
    RecordEvent(WM_KEYUP, VK_RETURN, 1U << 24);
    Check(!recording && settings.count == 1 && settings.keys[0] == PAD_ENTER,
          "extended Enter recorded as numpad Enter");
    BeginRecording();
    RecordEvent(WM_KEYDOWN, 'Q', 0);
    RecordEvent(WM_KEYDOWN, VK_ESCAPE, 0);
    Check(!recording && settings.count == 1 && settings.keys[0] == PAD_ENTER, "Escape cancels");
    BeginRecording();
    RecordEvent(WM_KEYDOWN, 'Q', 0);
    WindowProc(mainWindow, WM_ACTIVATEAPP, FALSE, 0);
    Check(!recording && settings.count == 1 && settings.keys[0] == PAD_ENTER, "focus loss cancels");
    BeginRecording();
    RecordEvent(WM_KEYDOWN, 'A', 0);
    RecordEvent(WM_KEYDOWN, 'B', 0);
    RecordEvent(WM_KEYDOWN, 'C', 0);
    RecordEvent(WM_KEYDOWN, 'D', 0);
    RecordEvent(WM_KEYUP, 'D', 0);
    Check(!recording && settings.count == 1 && settings.keys[0] == PAD_ENTER,
          "four-key attempt preserves the previous binding");
    Check(settings.seconds == 300 && !inputCalls, "recording does not change the interval or type");
    WindowProc(mainWindow, WM_COMMAND, MAKEWPARAM(ID_RESET, BN_CLICKED), 0);
    Check(settings.count == 2 && settings.keys[0] == VK_LMENU && settings.keys[1] == 'X' &&
          settings.seconds == 600, "reset restores default keybind and interval");
}

static void CheckBinding(UINT first, UINT second, UINT third)
{
    int n;
    Configure(300, first, second, third);
    active = TRUE;
    PressCombo();
    Check(active && completeCombos == 1 && inputCalls == 1, "one complete press and release batch");
    StopTimer();
    for (n = 0; n < 2 * expected.count; ++n) {
        ResetRecorder();
        partialReturn = n;
        active = TRUE;
        PressCombo();
        Check(!active && IsWindowEnabled(activateButton), "partial input stops and allows retry");
        Check(inputCalls == (n ? 2 : 1), "release only when the partial send left keys down");
    }
}

static void CheckSkips(void)
{
    int i;
    const int held[] = {VK_SHIFT, VK_CONTROL, VK_MENU, VK_LWIN, VK_RWIN, 'A', 'B', 'C'};
    Configure(300, 'A', 'B', 'C');
    active = TRUE;
    foregroundWindow = NULL;
    PressCombo();
    foregroundWindow = mainWindow;
    PressCombo();
    foregroundWindow = GetDesktopWindow();
    gameFocused = FALSE;
    PressCombo();
    Check(active && inputCalls == 0, "no input without a foreground game");
    gameFocused = TRUE;
    loseFocus = TRUE;
    PressCombo();
    Check(active && inputCalls == 0 && !foregroundWindow, "focus loss before send skips the press");
    foregroundWindow = GetDesktopWindow();
    loseFocus = FALSE;
    for (i = 0; i < (int)(sizeof(held) / sizeof(*held)); ++i) {
        heldKey = held[i];
        PressCombo();
    }
    Check(active && inputCalls == 0, "skip if a modifier or any bound key is held");
    heldKey = 0;
    PressCombo();
    Check(inputCalls == 1 && completeCombos == 1, "next eligible press has no backlog");
    StopTimer();
    WindowProc(mainWindow, WM_TIMER, TIMER_START, 0);
    WindowProc(mainWindow, WM_TIMER, TIMER_REPEAT, 0);
    Check(!active && inputCalls == 1, "stale timers cannot send after stop");
    Configure(300, VK_NUMPAD4, VK_DECIMAL, PAD_ENTER);
    active = TRUE;
    heldKey = VK_LEFT;
    PressCombo();
    heldKey = VK_DELETE;
    PressCombo();
    heldKey = VK_RETURN;
    PressCombo();
    Check(active && !inputCalls, "held Num Lock aliases and Enter prevent a press");
    StopTimer();
}

static void CheckFiveMinuteTimer(void)
{
    WCHAR status[256];
    Configure(1, VK_LSHIFT, VK_LCONTROL, 'A');
    CheckInterval(L"00", L"05", L"00", 300);
    WindowProc(mainWindow, WM_COMMAND, MAKEWPARAM(ID_ACTIVATE, BN_CLICKED), 0);
    Check(active && startupMs == 10000 && !repeatMs && !inputCalls, "activation defers first press");
    Check(settings.seconds == 300, "Activate uses the edited interval");
    WindowProc(mainWindow, WM_TIMER, TIMER_REPEAT, 0);
    Check(!inputCalls, "stale repeat cannot bypass the startup delay");
    /* Advance this one timer manually, then induce a partial send to exercise recovery. */
    WindowProc(mainWindow, WM_TIMER, TIMER_START, 0);
    Check(repeatMs == 300000 && completeCombos == 1, "five-minute Windows timer and first chord");
    WindowProc(mainWindow, WM_TIMER, TIMER_START, 0);
    Check(completeCombos == 1, "duplicate startup message cannot repeat a chord");
    ResetRecorder();
    partialReturn = 3;
    failCleanup = 1;
    WindowProc(mainWindow, WM_TIMER, TIMER_REPEAT, 0);
    GetWindowTextW(statusLabel, status, 256);
    Check(!active && inputCalls == 2, "failed release stops the repeat timer");
    Check(wcsstr(status, L"release") != NULL, "failed cleanup displays a release instruction");
}

static int CheckTiming(HWND window, int startupOnly, UINT seconds)
{
    MSG message;
    int result, before, target = startupOnly ? 1 : 2;
    UINT interval = seconds * 1000;
    if (seconds == 600) Configure(600, VK_LMENU, 'X', 0);
    else Configure(seconds, VK_LSHIFT, VK_LCONTROL, 'A');
    timedRun = TRUE;
    activationTick = GetTickCount();
    WindowProc(window, WM_COMMAND, MAKEWPARAM(ID_ACTIVATE, BN_CLICKED), 0);
    Check(active && !IsWindowEnabled(activateButton), "real activation state");
    Check(!IsWindowVisible(window), "test window remains hidden");
    if (!SetTimer(window, WATCHDOG_TIMER, 30000 + (startupOnly ? 0 : interval), NULL)) {
        Check(0, "watchdog timer creation");
        WindowProc(window, WM_CLOSE, 0, 0);
        return 1;
    }
    printf("Waiting for real timer events, about %u seconds.\n", 10U + (startupOnly ? 0 : interval / 1000));
    while ((result = GetMessageW(&message, NULL, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
        if (completeCombos == target && active) {
            DWORD delay = firstTick - activationTick;
            printf("First press after %lu ms. Requested repeat %u ms.\n", (unsigned long)delay, repeatMs);
            Check(delay >= 9900 && delay <= 20000, "real startup near ten seconds");
            Check(repeatMs == interval, "correct repeat requested");
            Check(observedTimerCount == target && observedTimers[0] == TIMER_START,
                  "expected timer count and startup order");
            if (!startupOnly) {
                DWORD elapsed = secondTick - firstTick;
                printf("Repeat after %lu ms.\n", (unsigned long)elapsed);
                Check(elapsed >= interval - 100 && elapsed <= interval + 10000, "real repeat interval");
                Check(observedTimers[1] == TIMER_REPEAT, "real repeat timer delivered second");
            }
            KillTimer(window, WATCHDOG_TIMER);
            before = inputCalls;
            WindowProc(window, WM_COMMAND, MAKEWPARAM(ID_DEACTIVATE, BN_CLICKED), 0);
            Check(!active && !IsWindow(window), "Deactivate stops and destroys the window");
            WindowProc(window, WM_TIMER, TIMER_REPEAT, 0);
            Check(inputCalls == before, "no input at or after Deactivate");
        }
    }
    Check(result == 0, "deactivation posted WM_QUIT");
    Check(completeCombos == target && !active && !IsWindow(window), "exact timed batches and full shutdown");
    return failures ? 1 : 0;
}

int main(int argc, char **argv)
{
    WNDCLASSEXW hostClass;
    HWND window;
    int result;
    int startupOnly = argc == 2 && strcmp(argv[1], "--startup-only") == 0;
    int fiveMinutes = argc == 2 && strcmp(argv[1], "--five-minutes") == 0;
    int tenMinutes = argc == 2 && strcmp(argv[1], "--ten-minutes") == 0;
    if (argc != 1 && !startupOnly && !fiveMinutes && !tenMinutes) {
        printf("Usage: AltXTimerIntegration.exe [--startup-only | --five-minutes | --ten-minutes]\n");
        return 2;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("AltX v2 hidden test. Keyboard injection and focus are intercepted.\n");
    ZeroMemory(&hostClass, sizeof(hostClass));
    hostClass.cbSize = sizeof(hostClass);
    hostClass.hInstance = GetModuleHandleW(NULL);
    hostClass.lpfnWndProc = TestHostProc;
    hostClass.lpszClassName = L"AltXTimer.HiddenIntegrationTest.2";
    if (!RegisterClassExW(&hostClass)) {
        printf("FAIL: test class creation (%lu)\n", (unsigned long)GetLastError());
        return 1;
    }
    ResetRecorder();
    window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        hostClass.lpszClassName, L"AltXTimer hidden production integration test",
        WS_OVERLAPPED, 0, 0, 560, 480, NULL, NULL, hostClass.hInstance, NULL);
    if (!window) {
        printf("FAIL: hidden test window creation (%lu)\n", (unsigned long)GetLastError());
        return 1;
    }
    Check(!IsWindowVisible(window) && mainWindow == window && activateButton && deactivateButton &&
          hoursEdit && minutesEdit && secondsEdit && statusLabel, "production controls ready and hidden");
    CheckConfiguration();
    CheckStorage();
    CheckRecorder();
    CheckBinding('A', 0, 0);
    CheckBinding(VK_LMENU, 'X', 0);
    CheckBinding(VK_LSHIFT, VK_LCONTROL, 'A');
    CheckBinding(VK_RCONTROL, VK_RIGHT, 0);
    CheckBinding(VK_HOME, VK_DELETE, VK_DIVIDE);
    CheckBinding(VK_NUMPAD4, VK_DECIMAL, 0);
    CheckBinding(PAD_ENTER, 0, 0);
    CheckBinding('A', 'B', 'C');
    CheckSkips();
    CheckFiveMinuteTimer();
    printf("Checked recorder, storage, intervals, five-minute schedule, one to three keys, cleanup and skips.\n");
    if (failures) {
        WindowProc(window, WM_CLOSE, 0, 0);
        result = 1;
    } else {
        result = CheckTiming(window, startupOnly, tenMinutes ? 600 : fiveMinutes ? 300 : 1);
    }
    printf("%s with %d failure(s).\n", result ? "FAIL" : "PASS", failures);
    return result;
}
