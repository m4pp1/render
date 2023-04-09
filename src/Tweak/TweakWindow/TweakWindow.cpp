#include "stdafx.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#include "Tweak/TweakWindow/TweakControlCallback.h"
#include "Tweak/TweakWindow/TweakControlFloat.h"
#include "Tweak/TweakWindow/TweakControlRangedFloat.h"
#include "Tweak/TweakWindow/TweakControlInt.h"
#include "Tweak/TweakWindow/TweakControlRangedInt.h"
#include "Tweak/TweakWindow/TweakControlBool.h"
#include "Tweak/TweakWindow/TweakGroup.h"
#include "Tweak/TweakSystem/TweakSystem.h"
#include "Tweak/TweakSystem/TweakVar.h"
#include "System/FileSystem.h"
#include "System/Log.h"
#include "System/Windows/WindowsApplicationInitData.h" // we are tied to WINDOWS
#include "resource/resource.h"

const char* TweakWindow::OpenGroupsFilename = "TweakOpenGroups.txt";
TweakWindow* TweakWindow::m_instance = NULL;

TweakWindow::TweakWindow(const ApplicationInitData& initData)
{
    const WindowsApplicationInitData& winInitData = static_cast<const WindowsApplicationInitData&>(initData);
    m_hInst = winInitData.m_hInstance;

    TweakSystem::Get().SetTweakWindow(this);
    m_instance = this;

    // register window class
    WNDCLASSEXW wcex;

    wcex.cbSize = sizeof(WNDCLASSEX);

    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = StaticWndProc;
    wcex.cbClsExtra = 0;
    wcex.cbWndExtra = 0;
    wcex.hInstance = winInitData.m_hInstance;
    wcex.hIcon = 0;
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wcex.lpszMenuName = 0;
    wcex.lpszClassName = L"TweakWindow";
    wcex.hIconSm = 0;

    RegisterClassExW(&wcex);

    //
    RECT mainRect;
    GetWindowRect(winInitData.m_hWnd, &mainRect);

    int xBorder = GetSystemMetrics(SM_CXBORDER);

    // create a Window next adjacent to hMainWnd
    // give it a wndProc which points to us
    m_hWnd = CreateWindowW(
        wcex.lpszClassName,
        L"Tweaker",
        WS_OVERLAPPEDWINDOW | WS_VSCROLL,
        mainRect.right + xBorder,
        mainRect.top,
        WindowWidth,
        mainRect.bottom - mainRect.top,
        nullptr, nullptr, winInitData.m_hInstance, nullptr);
    assert(winInitData.m_hWnd);

    #if 1 // show tweak window by default (this can cause the main window to lose focus if we breakpoint during startup)
    int nCmdShow = winInitData.m_nCmdShow;
    if (nCmdShow == SW_SHOW || nCmdShow == SW_SHOWDEFAULT)
        nCmdShow = SW_SHOWNOACTIVATE;
    else if (nCmdShow == SW_SHOWMINIMIZED)
        nCmdShow = SW_SHOWMINNOACTIVE;
    ShowWindow(m_hWnd, nCmdShow);
    #endif

    UpdateWindow(m_hWnd);

    ShowScrollBar(m_hWnd, SB_VERT, TRUE);

    m_hFont = CreateFont(
        FontHeight, 0,
        0, 0, 
        FW_DONTCARE,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, 
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY,
        FF_DONTCARE,
        L"Tahoma");

    LoadOpenGroups();

    m_root = new TweakGroup(m_hInst, m_hWnd, m_hFont, "", "Root");

    m_groupOpenBitmap[0] = (HBITMAP)LoadImage(GetModuleHandle(NULL), MAKEINTRESOURCE(IDB_TWEAK_UNCHECKED), IMAGE_BITMAP, 0, 0, LR_DEFAULTCOLOR | LR_LOADMAP3DCOLORS | LR_LOADTRANSPARENT);
    m_groupOpenBitmap[1] = (HBITMAP)LoadImage(GetModuleHandle(NULL), MAKEINTRESOURCE(IDB_TWEAK_CHECKED), IMAGE_BITMAP, 0, 0, LR_DEFAULTCOLOR | LR_LOADMAP3DCOLORS | LR_LOADTRANSPARENT);
}

TweakWindow::~TweakWindow()
{
    DeleteObject(m_groupOpenBitmap[0]);
    DeleteObject(m_groupOpenBitmap[1]);

    DeleteObject(m_hFont);

    delete m_root;
    CloseWindow(m_hWnd);

    TweakSystem::Get().SetTweakWindow(NULL);
    m_instance = NULL;
}

void TweakWindow::Register(TweakBase* var)
{
    TweakGroup* leafGroup = m_root->BuildPathTo(var->GetName());

    TweakControl* control = CreateControl(var, leafGroup->GetHWND(), 0);
    control->UpdateFromVar();

    leafGroup->AddTweakControl(control);

    Reposition();
}

void TweakWindow::Unregister(TweakBase* var)
{
    m_root->RemoveTweakVar(var);

    Reposition();
}

void TweakWindow::NotifyChangedExternally(TweakBase* var)
{
    TweakControl* control = m_root->FindControlForTweakVar(var);
    control->UpdateFromVar();
}

void TweakWindow::LoadOpenGroups()
{
    std::string opendb = FileSystem::GetAppDataPath() + OpenGroupsFilename;
    FILE* fin;
    
    if (!fopen_s(&fin, opendb.c_str(), "rt"))
    {
        while (!feof(fin))
        {
            char line[512];
            fgets(line, sizeof(line), fin);
            if (strlen(line))
            {
                line[strlen(line) - 1] = 0;
                m_openGroups[line] = true;
            }
        }
        fclose(fin);
    }
}

void TweakWindow::SetGroupOpen(const std::string& name, bool open)
{
    m_openGroups[name] = open;

    std::string opendb = FileSystem::GetAppDataPath() + OpenGroupsFilename;
    FILE* fout;
    if (!fopen_s(&fout, opendb.c_str(), "wt"))
    {
        for (OpenGroupMap::const_iterator iter = m_openGroups.begin(); iter != m_openGroups.end(); ++iter)
            if (iter->second)
                fputs((iter->first + "\n").c_str(), fout);
        fclose(fout);
    }
}

bool TweakWindow::IsGroupOpen(const std::string& name)
{
    OpenGroupMap::iterator iter = m_openGroups.find(name);

    if (iter != m_openGroups.end())
        return iter->second;

    return false;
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
    case WM_SIZE:
        RealculateScrollBar();
        return DefWindowProc(hWnd, message, wParam, lParam);
    case WM_VSCROLL:
        HandleScroll(LOWORD(wParam), HIWORD(wParam));
        return 0;
    case WM_MOUSEWHEEL:
        {
            int zDelta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (zDelta < 0)
                HandleScroll(SB_PAGEDOWN, 0);
            else if (zDelta > 0)
                HandleScroll(SB_PAGEUP, 0);
        }
        return 0;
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

void TweakWindow::ReShowNoActivate()
{
    ShowWindow(m_hWnd, SW_HIDE);
    ShowWindow(m_hWnd, SW_SHOWNA);
}

void TweakWindow::MainWnd_Move(HWND hMainWnd, WORD x, WORD y)
{
    int xBorder = GetSystemMetrics(SM_CXBORDER);

    RECT rect;
    GetWindowRect(hMainWnd, &rect);

    int w = rect.right - rect.left;
    int h = rect.bottom - rect.top;

    MoveWindow(m_hWnd, x + w + xBorder, rect.top, WindowWidth, h, TRUE);
}

void TweakWindow::Reposition()
{
    m_lastHeight = m_root->Reposition();

    RealculateScrollBar();
}

void TweakWindow::RealculateScrollBar()
{
    RECT clientRect;
    GetClientRect(m_hWnd, &clientRect);
    int clientHeight = clientRect.bottom - clientRect.top;

    SCROLLINFO scrollInfo = { 0 };
    scrollInfo.cbSize = sizeof(scrollInfo);
    scrollInfo.fMask = SIF_RANGE | SIF_PAGE;
    scrollInfo.nPage = clientHeight;
    scrollInfo.nMin = 0;
    scrollInfo.nMax = m_lastHeight;
    SetScrollInfo(m_hWnd, SB_VERT, &scrollInfo, FALSE);
    ShowScrollBar(m_hWnd, SB_VERT, TRUE); // always show scrollbar, otherwise client rect differs
}

void TweakWindow::HandleScroll(int requestType, int thumbVal)
{
    SCROLLINFO scrollInfo;
    scrollInfo.cbSize = sizeof(scrollInfo);
    scrollInfo.fMask = SIF_ALL;
    GetScrollInfo(m_hWnd, SB_VERT, &scrollInfo);

    int oldPos = scrollInfo.nPos;
    int newPos = oldPos;
    switch (requestType)
    {
    case SB_TOP:
        newPos = 0;
        break;
    case SB_BOTTOM:
        newPos = scrollInfo.nMax;
        break;
    case SB_LINEUP:
        newPos -= 16;
        break;
    case SB_LINEDOWN:
        newPos += 16;
        break;
    case SB_PAGEUP:
        newPos -= (int)scrollInfo.nPage;
        break;
    case SB_PAGEDOWN:
        newPos += (int)scrollInfo.nPage;
        break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
        newPos = thumbVal;
        break;
    }

    newPos = std::max(newPos, 0);
    newPos = std::min(newPos, scrollInfo.nMax - (int)scrollInfo.nPage);

    ScrollWindow(m_hWnd, 0, -(newPos - oldPos), NULL, NULL);
    SetScrollPos(m_hWnd, SB_VERT, newPos, TRUE);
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

TweakControl* TweakWindow::CreateControl(TweakBase* var, HWND hWndParent, int y)
{
    switch (var->GetType())
    {
    case TweakBase::Type_Callback:
        return new TweakControlCallback(m_hInst, hWndParent, m_hFont, var);

    case TweakBase::Type_Float:
        return new TweakControlFloat(m_hInst, hWndParent, m_hFont, var);

    case TweakBase::Type_RangedFloat:
        return new TweakControlRangedFloat(m_hInst, hWndParent, m_hFont, var);

    case TweakBase::Type_Int:
        return new TweakControlInt(m_hInst, hWndParent, m_hFont, var);

    case TweakBase::Type_RangedInt:
        return new TweakControlRangedInt(m_hInst, hWndParent, m_hFont, var);

    case TweakBase::Type_Bool:
        return new TweakControlBool(m_hInst, hWndParent, m_hFont, var);
    }

    assert(false);
    return NULL;
}
