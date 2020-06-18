// see https://renderdoc.org/docs/in_application_api.html

#include "stdafx.h"
#include "System/RenderDoc.h"
#include "contrib/RenderDoc/renderdoc_app.h"
#include <Windows.h>
#include <assert.h>

namespace RenderDoc
{
    RENDERDOC_API_1_1_2* g_api = NULL;
    bool g_isRunning = false;

    void Init()
    {
        // At init, on windows
        if (HMODULE mod = GetModuleHandleA("renderdoc.dll"))
        {
            pRENDERDOC_GetAPI RENDERDOC_GetAPI = (pRENDERDOC_GetAPI)GetProcAddress(mod, "RENDERDOC_GetAPI");
            int ret = RENDERDOC_GetAPI(eRENDERDOC_API_Version_1_1_2, (void **)&g_api);
            assert(ret == 1);

            g_isRunning = true;
        }
    }

    bool IsRunning()
    {
        return g_isRunning;
    }
}
