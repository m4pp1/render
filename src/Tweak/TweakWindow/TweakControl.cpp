#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"
#include "Tweak/TweakWindow/TweakWindow.h"

const char* GetNameTail(const char* name)
{
    const char* dot = strrchr(name, '.');

    if (dot)
        return dot + 1;

    return name;
}

const char* TweakControl::m_className = "TweakControl";
bool TweakControl::m_isRegistered = false;

const bool ShowControlBorder = 0;

void TweakControl::RegisterClass(HINSTANCE hInst)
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
    wcex.hbrBackground = (HBRUSH)(/*COLOR_WINDOW*/COLOR_BTNFACE + 1);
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
        RegisterClass(hInst);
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
