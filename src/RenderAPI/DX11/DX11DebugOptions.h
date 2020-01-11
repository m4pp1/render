#pragma once

#ifdef _DEBUG
    #define DEBUG_CREATE_DEBUG_DEVICE
    #define DEBUG_BREAK_ON_ERROR
    //#define DEBUG_BREAK_ON_WARNING // this will trip a lot due to duplicate debug names, so you'll have to skip all those first :(
#endif
