#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#include <CommCtrl.h>

// magic incantation to make tooltips work
#pragma comment(linker, \
    "\"/manifestdependency:type='Win32' "\
    "name='Microsoft.Windows.Common-Controls' "\
    "version='6.0.0.0' "\
    "processorArchitecture='*' "\
    "publicKeyToken='6595b64144ccf1df' "\
    "language='*'\"")

const bool ShowControlBorder = 0;

const char* TweakControl::m_className = "TweakControl";
bool TweakControl::m_isRegistered = false;

void TweakControl::RegisterWindowClass(HINSTANCE hInst)
{
    WNDCLASSEXA wcex;

    wcex.cbSize = sizeof(WNDCLASSEX);

    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = StaticWndProc;
    wcex.cbClsExtra = 0;
    wcex.cbWndExtra = 0;
    wcex.hInstance = hInst;
    wcex.hIcon = 0;
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wcex.lpszMenuName = 0;
    wcex.lpszClassName = m_className;
    wcex.hIconSm = 0;

    RegisterClassExA(&wcex);
}

TweakControl::TweakControl(HINSTANCE hInst, HWND hWndParent, HFONT hFont, TweakBase* var)
    : m_var(var)
    , m_hFont(hFont)
{
    if (!m_isRegistered)
    {
        RegisterWindowClass(hInst);
        m_isRegistered = true;
    }

    RECT parentClientRect;
    GetClientRect(hWndParent, &parentClientRect);

    int borderX = GetSystemMetrics(SM_CYBORDER);
    m_hWnd = CreateWindowA(
        m_className,
        "control",
        WS_CHILD | WS_VISIBLE | (ShowControlBorder ? WS_BORDER : 0),
        parentClientRect.left + borderX, 0,
        (parentClientRect.right - parentClientRect.left) - borderX, ControlTotalHeight,
        hWndParent,
        NULL,
        hInst,
        this);
    assert(m_hWnd);

    m_hToolTipWnd = CreateWindowEx(NULL, TOOLTIPS_CLASS, NULL,
        WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
        CW_USEDEFAULT, CW_USEDEFAULT,
        CW_USEDEFAULT, CW_USEDEFAULT,
        m_hWnd, NULL, hInst,
        NULL);

    SetWindowPos(m_hToolTipWnd, HWND_TOPMOST, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

TweakControl::~TweakControl()
{
    DestroyWindow(m_hWnd);
}

LRESULT TweakControl::StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    TweakControl* pThis = (TweakControl*)GetWindowLongPtr(hWnd, GWLP_USERDATA);

    if (message == WM_CREATE)
    {
        CREATESTRUCT* createStruct = (CREATESTRUCT*)lParam;

        SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)createStruct->lpCreateParams);
    }
    else if (pThis)
    {
        LRESULT lResult = 0;
        if (pThis->WndProc(hWnd, message, wParam, lParam, lResult))
            return lResult;
    }

    return DefWindowProc(hWnd, message, wParam, lParam);
}

bool TweakControl::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    switch (message)
    {
    case WM_PARENTNOTIFY:
        // send font to child
        if (LOWORD(wParam) == WM_CREATE)
        {
            SendMessage((HWND)lParam, WM_SETFONT, (WPARAM)m_hFont, 0);
        }
    }

    return false;
}

void TweakControl::SetTip(HWND hWnd, const std::string& text)
{
    std::wstring wString;
    wString.assign(text.begin(), text.end());

    TOOLINFO toolInfo = { 0 };
    toolInfo.cbSize = sizeof(toolInfo);
    toolInfo.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    toolInfo.uId = (UINT_PTR)m_hWnd;
    toolInfo.hwnd = m_hWnd;
    toolInfo.lpszText = (LPWSTR)wString.c_str();
    LRESULT res = SendMessage(m_hToolTipWnd, TTM_ADDTOOL, 0, (LPARAM)&toolInfo);
}

const char* TweakControl::GetNameTail(const char* name)
{
    const char* dot = strrchr(name, '.');

    if (dot)
        return dot + 1;

    return name;
}

std::string TweakControl::GetNameTailWithoutComment(const char* name)
{
    const char* tail = GetNameTail(name);
    std::string str(tail);

    size_t offset = str.find(" (");
    if (offset != std::string::npos)
    {
        str = str.substr(0, offset);
    }

    return str;
}

std::string TweakControl::GetNameTailComment(const char* name)
{
    const char* tail = GetNameTail(name);
    std::string str(tail);
    std::string ret;

    size_t offset = str.find(" (");
    if (offset != std::string::npos)
    {
        ret = str.substr(offset + 2, str.length() - (offset + 2) - 1);
    }

    return ret;
}
