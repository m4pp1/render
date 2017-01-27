#include "stdafx.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#include "Tweak/TweakWindow/TweakControlCallback.h"
#include "Tweak/TweakWindow/TweakControlFloat.h"
#include "Tweak/TweakWindow/TweakControlRangedFloat.h"
#include "Tweak/TweakWindow/TweakGroup.h"
#include "Tweak/TweakSystem.h"
#include "Tweak/TweakVar.h"

TweakWindow* TweakWindow::m_instance = NULL;

TweakWindow::TweakWindow(HWND hMainWnd, HINSTANCE hInst, int nCmdShow)
    : m_hInst(hInst)
{
    TweakSystem::Get().SetTweakWindow(this);
    m_instance = this;

    // register window class
    WNDCLASSEXW wcex;

    wcex.cbSize = sizeof(WNDCLASSEX);

    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = StaticWndProc;
    wcex.cbClsExtra = 0;
    wcex.cbWndExtra = 0;
    wcex.hInstance = hInst;
    wcex.hIcon = 0;// LoadIcon(hInst, MAKEINTRESOURCE(IDI_RENDER));
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)(/*COLOR_WINDOW*/COLOR_BTNFACE + 1);
    wcex.lpszMenuName = 0;//MAKEINTRESOURCEW(IDC_RENDER);
    wcex.lpszClassName = L"TweakWindow";
    wcex.hIconSm = 0;// LoadIcon(wcex.hInstance, MAKEINTRESOURCE(IDI_SMALL));

    RegisterClassExW(&wcex);

    //
    RECT mainRect;
    GetWindowRect(hMainWnd, &mainRect);

    int xBorder = GetSystemMetrics(SM_CXBORDER);

    // create a Window next adjacent to hMainWnd
    // give it a wndProc which points to us
    m_hWnd = CreateWindowW(
        wcex.lpszClassName,
        L"Tweaker",
        WS_OVERLAPPEDWINDOW,
        mainRect.right + xBorder,
        mainRect.top,
        TweakControl::WindowWidth,
        mainRect.bottom - mainRect.top,
        nullptr, nullptr, hInst, nullptr);
    assert(m_hWnd);

    #if 1 // show tweak window by default (this can cause the main window to lose focus if we breakpoint during startup)
    if (nCmdShow == SW_SHOW || nCmdShow == SW_SHOWDEFAULT)
        nCmdShow = SW_SHOWNOACTIVATE;
    else if (nCmdShow == SW_SHOWMINIMIZED)
        nCmdShow = SW_SHOWMINNOACTIVE;
    ShowWindow(m_hWnd, nCmdShow);
    #endif

    UpdateWindow(m_hWnd);

    m_hFont = CreateFont(
        13, 0, 
        0, 0, 
        FW_DONTCARE,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, 
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY,
        FF_DONTCARE,
        L"Tahoma");

    m_root = new TweakGroup(m_hInst, m_hWnd, "Root");
}

TweakWindow::~TweakWindow()
{
    DeleteObject(m_hFont);

    delete m_root;

    TweakSystem::Get().SetTweakWindow(NULL);
    m_instance = NULL;
}

std::vector<TweakControl*>::iterator TweakWindow::FindTweakBase(TweakBase* base)
{
    for (std::vector<TweakControl*>::iterator iter = m_controls.begin(); iter != m_controls.end(); ++iter)
    {
        TweakControl* control = *iter;
        if (control->GetVar() == base)
            return iter;
    }

    return m_controls.end();
}

void TweakWindow::Register(TweakBase* var)
{
    TweakGroup* leafGroup = m_root->BuildPath(var->GetName());

    TweakControl* control = CreateControl(var, leafGroup->GetHWND(), 0);
    control->UpdateFromVar();

    leafGroup->AddTweakControl(control);

    m_root->Reposition();
}

void TweakWindow::Unregister(TweakBase* var)
{
    m_root->RemoveTweakVar(var);
/*

    std::vector<TweakControl*>::iterator iter = FindTweakBase(var);
    assert(iter != m_controls.end());

    TweakControl* control = *iter;

    m_controls.erase(iter);

    delete control;

    m_nextY = 0;
    for (std::vector<TweakControl*>::iterator iter = m_controls.begin(); iter != m_controls.end(); ++iter)
    {
        TweakControl* control = (*iter);
        HWND hWnd = control->m_group.m_hWnd;

        RECT rect;
        GetWindowRect(hWnd, &rect);

        int height = TweakControl::GroupHeight;

        rect.top = m_nextY;
        rect.bottom = rect.top + height;

        MoveWindow(hWnd, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE);

        m_nextY += height;
    }

    // TODO: reposition all controls (eg. if one was deleted from the middle)
*/
}

void TweakWindow::NotifyChangedExternally(TweakBase* var)
{
    std::vector<TweakControl*>::iterator iter = FindTweakBase(var);
    assert(iter != m_controls.end());

    TweakControl* control = *iter;
    control->UpdateFromVar();
}

TweakControl* TweakWindow::CreateControl(TweakBase* var, HWND hWndParent, int y)
{
    switch (var->GetType())
    {
    case TweakBase::Type_Callback:
        return new TweakControlCallback(m_hInst, hWndParent, y, var);

    case TweakBase::Type_Float:
        return new TweakControlFloat(m_hInst, hWndParent, y, var);

    case TweakBase::Type_RangedFloat:
        return new TweakControlRangedFloat(m_hInst, hWndParent, y, var);
    }

    assert(false);
    return NULL;
}

LRESULT CALLBACK TweakWindow::StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    assert(m_instance);
    return m_instance->WndProc(hWnd, message, wParam, lParam);
}

LRESULT CALLBACK TweakWindow::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CLOSE:
        ToggleShow();
        return 0;
    case WM_PARENTNOTIFY:
        // send font to child
        if (LOWORD(wParam) == WM_CREATE)
        {
            SendMessage((HWND)lParam, WM_SETFONT, (WPARAM)m_hFont, 0);
        }
        return DefWindowProc(hWnd, message, wParam, lParam);
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }

    return 0;
}

void TweakWindow::ToggleShow()
{
    if (IsWindowVisible(m_hWnd))
        ShowWindow(m_hWnd, SW_HIDE);
    else
        ShowWindow(m_hWnd, SW_SHOW);
}

void TweakWindow::MainWnd_Move(HWND hMainWnd, WORD x, WORD y)
{
    int xBorder = GetSystemMetrics(SM_CXBORDER);

    RECT rect;
    GetWindowRect(hMainWnd, &rect);

    int w = rect.right - rect.left;
    int h = rect.bottom - rect.top;

    MoveWindow(m_hWnd, x + w + xBorder, rect.top, TweakControl::WindowWidth, h, TRUE);
}

void TweakWindow::ReportLastError(const LPTSTR lpszFunction)
{
    LPVOID lpMsgBuf;
    LPVOID lpDisplayBuf;
    DWORD dw = GetLastError();

    FormatMessage(
        FORMAT_MESSAGE_ALLOCATE_BUFFER |
        FORMAT_MESSAGE_FROM_SYSTEM |
        FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL,
        dw,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPTSTR)&lpMsgBuf,
        0, NULL);

    // Display the error message and exit the process

    lpDisplayBuf = (LPVOID)LocalAlloc(LMEM_ZEROINIT,
        (lstrlen((LPCTSTR)lpMsgBuf) + lstrlen((LPCTSTR)lpszFunction) + 40) * sizeof(TCHAR));
    swprintf_s((LPTSTR)lpDisplayBuf,
        LocalSize(lpDisplayBuf) / sizeof(TCHAR),
        TEXT("%s failed with error %d: %s"),
        lpszFunction, dw, (wchar_t*)lpMsgBuf);
    MessageBox(NULL, (LPCTSTR)lpDisplayBuf, TEXT("Error"), MB_OK);

    LocalFree(lpMsgBuf);
    LocalFree(lpDisplayBuf);
}

void TweakWindow::HACK_ForceReposition()
{
    m_root->Reposition();
}
