#include "stdafx.h"
#include "Tweak/TweakWindow/TweakGroup.h"
#include "Tweak/TweakWindow/TweakControl.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#include "Tweak/TweakSystem/TweakVar.h"

struct StackString
{
    StackString(const size_t numBytes)
        : m_num(numBytes)
    {
        m_str = new char[m_num + 1];
    }
    ~StackString()
    {
        delete[] m_str;
    }

    char* m_str;
    size_t m_num;
};

const TCHAR* TweakGroup::m_className = L"TweakGroup";
bool TweakGroup::m_isRegistered = false;

void TweakGroup::RegisterWindowClass(HINSTANCE hInst)
{
    WNDCLASSEX wcex;

    wcex.cbSize = sizeof(wcex);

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

    ATOM hClass = RegisterClassEx(&wcex);
    assert(hClass);
}

TweakGroup::TweakGroup(HINSTANCE hInst, HWND hWndParent, HFONT hFont, const std::string& parentName, const char* name)
    : m_name(name)
    , m_hInst(hInst)
    , m_hFont(hFont)
{
    if (!m_isRegistered)
    {
        RegisterWindowClass(hInst);
        m_isRegistered = true;
    }

    if (parentName.length())
        m_fullName = parentName + "." + m_name;
    else
        m_fullName = m_name;

#if 0
    m_open = true;
#else
    m_open = TweakWindow::Get()->IsGroupOpen(m_fullName);
#endif

    RECT parentClientRect;
    BOOL ok = GetClientRect(hWndParent, &parentClientRect);
    assert(ok);

    size_t len = strlen(name);
    wchar_t* wideName = new wchar_t[len + 1];
    mbstowcs_s(NULL, wideName, len + 1, name, len);

    // create the group window, which will enclose all children
    int borderX = GetSystemMetrics(SM_CXBORDER);
    m_hWnd = CreateWindow(
        m_className,
        wideName,
        WS_CHILD | WS_VISIBLE | WS_BORDER,
        parentClientRect.left + borderX, 0,
        parentClientRect.right - parentClientRect.left - borderX, TweakControl::GetHeight(),
        hWndParent,
        NULL,
        hInst,
        this);
    assertm(m_hWnd, "failed: GetLastError() returned %d", GetLastError());

    //
    int collapseWidth = 15;
    int collapseHeight = CaptionHeight;
    m_hCollapseButton = CreateWindow(
        L"BUTTON",
        L"+",
        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_OWNERDRAW,
        4, BorderSize,
        collapseWidth, collapseHeight,
        m_hWnd,
        NULL,
        hInst,
        this);
    assert(m_hCollapseButton);
    SendMessage(m_hCollapseButton, BM_SETCHECK, m_open ? BST_CHECKED : BST_UNCHECKED, 0);

    // create a label
    int labelYOffs = (CaptionHeight - TweakWindow::FontHeight) / 2;
    HWND hStaticWnd = CreateWindow(
        L"STATIC",
        wideName,
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        4 + collapseWidth + 4, BorderSize + labelYOffs,
        parentClientRect.right - parentClientRect.left - borderX, TweakWindow::FontHeight,
        m_hWnd,
        NULL,
        hInst,
        this);
    assert(hStaticWnd);

    delete[] wideName;
}

TweakGroup::~TweakGroup()
{
    DestroyWindow(m_hWnd);
}

LRESULT TweakGroup::StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    TweakGroup* pThis = (TweakGroup*)GetWindowLongPtr(hWnd, GWLP_USERDATA);

    if (message == WM_NCCREATE)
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

bool TweakGroup::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    switch (message)
    {
    case WM_COMMAND:
        if ((HWND)lParam == m_hCollapseButton && HIWORD(wParam) == BN_CLICKED)
        {
            m_open = !m_open;
            TweakWindow::Get()->SetGroupOpen(m_fullName, m_open);
            TweakWindow::Get()->Reposition();
        }
        break;

    case WM_DRAWITEM:
        {
            DRAWITEMSTRUCT* drawItem = (DRAWITEMSTRUCT*)lParam;
            HDC hDC = drawItem->hDC;
        
            HBITMAP hBitmap = TweakWindow::Get()->GetGroupOpenBitmap(m_open);
            HDC hMemDC = CreateCompatibleDC(hDC);
        
            const RECT& rect = drawItem->rcItem;
            HGDIOBJ hOldBitmap = SelectObject(hMemDC, hBitmap);
            BitBlt(hDC, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, hMemDC, 0, 0, SRCCOPY);
            SelectObject(hMemDC, hOldBitmap);
        
            DeleteDC(hMemDC);
        }
        lResult = 0;
        return true;

    case WM_PARENTNOTIFY:
        // send font to child
        if (LOWORD(wParam) == WM_CREATE)
        {
            SendMessage((HWND)lParam, WM_SETFONT, (WPARAM)m_hFont, 0);
        }
        break;
    }

    return false;
}

TweakGroup* TweakGroup::BuildPathTo(const char* fullName)
{
    const char* dot = strchr(fullName, '.');
    if (dot)
    {
        StackString base(dot - fullName);
        strncpy_s(base.m_str, base.m_num + 1, fullName, base.m_num);

        // recursively search beneath for the path, if we find it, return it
        for(std::vector<TweakGroup*>::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
        {
            TweakGroup* childGroup = *iter;

            if (childGroup->m_name == base.m_str)
            {
                return childGroup->BuildPathTo(dot + 1);
            }
        }

        // 'base' does not exist at this level
        // so create it
        TweakGroup* newChild = new TweakGroup(m_hInst, m_hWnd, m_hFont, m_fullName, base.m_str);

        m_children.push_back(newChild);

        // and recurse
        return newChild->BuildPathTo(dot + 1);
    }
    else
    {
        // no more dots remain, so the leaf node to create isn't a group
        return this;
    }
}

void TweakGroup::RemoveTweakVar(TweakBase* var)
{
    RemoveTweakVar(var, var->GetName());
}

void TweakGroup::RemoveTweakVar(TweakBase* var, const char* name)
{
    const char* dot = strchr(name, '.');
    if (dot)
    {
        StackString base(dot - name);
        strncpy_s(base.m_str, base.m_num + 1, name, base.m_num);

        // recursively search beneath for the path
        for (std::vector<TweakGroup*>::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
        {
            TweakGroup* childGroup = *iter;

            if (childGroup->m_name == base.m_str)
            {
                // recurse
                childGroup->RemoveTweakVar(var, dot + 1);

                // if the node is now empty, remove it and un-recurse
                if (childGroup->m_children.size() == 0 && childGroup->m_controls.size() == 0)
                {
                    m_children.erase(iter);
                    delete childGroup;
                }

                return;
            }
        }

        // we didn't find the path
        assert(false);
    }
    else
    {
        // we're at a leaf node, find the control in it
        for (std::vector<TweakControl*>::iterator iter = m_controls.begin(); iter != m_controls.end(); ++iter)
        {
            TweakControl* childControl = *iter;
            const char* childControlName = childControl->GetVar()->GetName();
            const char* lastDot = strrchr(childControlName, '.');

            if (lastDot)
                childControlName = lastDot + 1;

            if (childControlName == name)
            {
                // we found it, remove it
                m_controls.erase(iter);

                // delete it
                delete childControl;

                // and bail
                return;
            }
        }

        assert(false); // we didn't find the node in the leaf
    }
}

TweakControl* TweakGroup::FindControlForTweakVar(TweakBase* var)
{
    for (std::vector<TweakGroup*>::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        TweakGroup* childGroup = (*iter);
        TweakControl* ret = childGroup->FindControlForTweakVar(var);

        if (ret)
            return ret;
    }

    for (std::vector<TweakControl*>::iterator iter = m_controls.begin(); iter != m_controls.end(); ++iter)
    {
        TweakControl* childControl = *iter;

        if (childControl->GetVar() == var)
            return childControl;
    }

    return NULL;
}

int TweakGroup::Reposition()
{
    return Reposition(0, 0);
}

int TweakGroup::Reposition(int startY, int indent)
{
    HWND hWndParent = GetParent(m_hWnd);
    RECT parentRect;
    GetClientRect(hWndParent, &parentRect);
    
    int parentClientWidth = parentRect.right - parentRect.left;
    int groupWidth = parentClientWidth - GroupIndent * 2;

    int yo = BorderSize + TweakWindow::FontHeight + PostCaptionGap;

    if (m_open)
    {
        for (std::vector<TweakGroup*>::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
        {
            TweakGroup* childGroup = (*iter);

            ShowWindow(childGroup->m_hWnd, SW_SHOWNA);

            int childHeight = childGroup->Reposition(yo, indent + 1);

            yo += childHeight + InterControlGap;
        }
        yo -= InterControlGap;

        yo += PreControlsGap;

        for (std::vector<TweakControl*>::iterator iter = m_controls.begin(); iter != m_controls.end(); ++iter)
        {
            TweakControl* childControl = *iter;
            int controlHeight = childControl->GetHeight();

            ShowWindow(childControl->GetHWND(), SW_SHOW);

            RECT groupRect;
            GetClientRect(m_hWnd, &groupRect);
            int width = (groupRect.right - groupRect.left) - (ControlIndent * 2);

            MoveWindow(childControl->GetHWND(), ControlIndent, yo, width, controlHeight, TRUE);

            RECT childClientRect;
            GetClientRect(childControl->GetHWND(), &childClientRect);
            childControl->Resize(childClientRect.right - childClientRect.left);

            yo += controlHeight + InterControlGap;
        }
        yo -= InterControlGap;
    }
    else
    {
        yo += BorderSize; // hack tbh

        for (std::vector<TweakGroup*>::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
        {
            TweakGroup* childGroup = (*iter);

            ShowWindow(childGroup->m_hWnd, SW_HIDE);
        }

        for (std::vector<TweakControl*>::iterator iter = m_controls.begin(); iter != m_controls.end(); ++iter)
        {
            TweakControl* childControl = *iter;
            ShowWindow(childControl->GetHWND(), SW_HIDE);
        }
    }

    yo += BorderSize;

    MoveWindow(m_hWnd, GroupIndent, startY + GroupIndent, groupWidth, yo, TRUE);

    return yo;
}
