#pragma once
#include "stdafx.h"

class SubclassContainer
{
public:
    virtual ~SubclassContainer() {}
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult) = 0;
};

class Subclass
{
public:
    Subclass()
        : m_hOldWndProc(NULL)
        , m_hWnd(0)
    {
    }

    void Init(SubclassContainer* container, HWND hWnd)
    {
        assert(hWnd && container); // validate inputs, possibly call TweakWindow::ReportLastError(L"myfunc");
        assert(m_hOldWndProc == NULL); // check not already in use

        m_container = container;
        m_hWnd = hWnd;

        SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)this);
        m_hOldWndProc = (WNDPROC)SetWindowLongPtr(hWnd, GWLP_WNDPROC, (LONG_PTR)StaticWndProc);
    }

    ~Subclass()
    {
        if (m_hOldWndProc)
            SetWindowLongPtr(m_hWnd, GWLP_WNDPROC, (LONG_PTR)m_hOldWndProc);
    }

    static LRESULT StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        Subclass* thisPtr = (Subclass*)GetWindowLongPtr(hWnd, GWLP_USERDATA);
        LRESULT lResult = 0;

        if (thisPtr->m_container->WndProc(hWnd, message, wParam, lParam, lResult) == true)
            return lResult;

        return CallWindowProc(thisPtr->m_hOldWndProc, hWnd, message, wParam, lParam);
    }

    HWND m_hWnd;

private:
    SubclassContainer* m_container;
    WNDPROC m_hOldWndProc;
};
