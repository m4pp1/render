#include "stdafx.h"
#include "Tweak/TweakWindow/TweakGroup.h"
#include "Tweak/TweakWindow/TweakControl.h"
#include "Tweak/TweakVar.h"
#include "DebugUtil/Log.h"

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

const char* TweakGroup::m_className = "TweakGroup";
bool TweakGroup::m_isRegistered = false;

void TweakGroup::RegisterClass(HINSTANCE hInst)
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

TweakGroup::TweakGroup(HINSTANCE hInst, HWND hWndParent, const char* name)
    : m_name(name) 
    , m_hInst(hInst)
{
    if (!m_isRegistered)
    {
        RegisterClass(hInst);
        m_isRegistered = true;
    }

    RECT parentClientRect;
    GetClientRect(hWndParent, &parentClientRect);

    // create the group window, which will enclose all children
    int borderX = GetSystemMetrics(SM_CXBORDER);
    m_hWnd = CreateWindowA(
        m_className,
        name,
        WS_CHILD | WS_VISIBLE | WS_THICKFRAME,
        parentClientRect.left + borderX, 0,
        parentClientRect.right - parentClientRect.left - borderX, TweakControl::ControlTotalHeight,
        hWndParent,
        NULL,
        hInst,
        this);
    assert(m_hWnd);

    // create a label
    HWND hStaticWnd = CreateWindowA(
        "STATIC",
        name,
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        0, BorderSize,
        parentClientRect.right - parentClientRect.left - borderX, CaptionHeight,
        m_hWnd,
        NULL,
        hInst,
        this);
    assert(hStaticWnd);
}

TweakGroup::~TweakGroup()
{
    DestroyWindow(m_hWnd);
}

LRESULT TweakGroup::StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    TweakGroup* pThis = (TweakGroup*)GetWindowLongPtr(hWnd, GWLP_USERDATA);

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

bool TweakGroup::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    /*
    for (std::vector<TweakControl*>::iterator iter = m_controls.begin(); iter != m_controls.end(); ++iter)
        if ((*iter)->WndProc(hWnd, message, wParam, lParam, lResult))
            return true;
    */

    switch (message)
    {
    case WM_PARENTNOTIFY:
        // send font to child
        if (LOWORD(wParam) == WM_CREATE)
        {
            HFONT hFont = (HFONT)SendMessage(m_hWnd, WM_GETFONT, 0, 0);
            SendMessage((HWND)lParam, WM_SETFONT, (WPARAM)hFont, 0);
        }
    }

    return false;
}

TweakGroup* TweakGroup::BuildPath(const char* fullName)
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
                return childGroup->BuildPath(dot + 1);
            }
        }

        // 'base' does not exist at this level
        // so create it
        TweakGroup* newChild = new TweakGroup(m_hInst, m_hWnd, base.m_str);

        m_children.push_back(newChild);

        // and recurse
        return newChild->BuildPath(dot + 1);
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

void TweakGroup::Reposition()
{
    Log("Repositioning...\n");
    Reposition(0, 0);
}

void TweakGroup::Reposition(int startY, int indent)
{
    int height = GetHeight();

    for (int i = 0; i < indent; i++)
        Log(" ");
    Log("%s @ %d (height=%d)\n", m_name.c_str(), startY, height);

    HWND hWndParent = GetParent(m_hWnd);
    RECT parentRect;
    GetClientRect(hWndParent, &parentRect);
    
    int parentClientWidth = parentRect.right - parentRect.left;
    int groupWidth = parentClientWidth - GroupIndent * 2;

    MoveWindow(m_hWnd, GroupIndent, startY + GroupIndent, groupWidth, height, TRUE);

    int yo = BorderSize + CaptionHeight + PostCaptionGap;
    for (std::vector<TweakGroup*>::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        TweakGroup* childGroup = (*iter);

        childGroup->Reposition(yo, indent + 1);

        int childHeight = childGroup->GetHeight();

        yo += childHeight;
    }

    yo += PreControlsGap;

    for (std::vector<TweakControl*>::iterator iter = m_controls.begin(); iter != m_controls.end(); ++iter)
    {
        TweakControl* childControl = *iter;
        int controlHeight = childControl->GetHeight();

        RECT groupRect;
        GetClientRect(m_hWnd, &groupRect);
        int width = (groupRect.right - groupRect.left) - (ControlIndent * 2);

        for (int i = 0; i < indent; i++)
            Log(" ");
        Log("%s @ %d (height=%d)\n", childControl->GetVar()->GetName(), startY, controlHeight);

        MoveWindow(childControl->GetHWND(), ControlIndent, yo, width, controlHeight, TRUE);

        RECT childClientRect;
        GetClientRect(childControl->GetHWND(), &childClientRect);
        childControl->Resize(childClientRect.right - childClientRect.left);

        yo += controlHeight + InterControlGap;
    }
}

int TweakGroup::GetHeight() const
{
    int height = BorderSize * 2 + CaptionHeight + PostCaptionGap;

    for (std::vector<TweakGroup*>::const_iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        TweakGroup* childGroup = (*iter);

        height += childGroup->GetHeight();
    }

    height += PreControlsGap;

    for (std::vector<TweakControl*>::const_iterator iter = m_controls.begin(); iter != m_controls.end(); ++iter)
    {
        TweakControl* control = (*iter);

        height += control->GetHeight() + InterControlGap;
    }

    height += FudgedFooterSize;

    return height;
}
