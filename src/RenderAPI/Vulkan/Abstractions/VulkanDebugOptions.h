#pragma once

#ifdef _DEBUG
    // retain debug information in descriptor sets
    // VK_VALIDATE_BINDINGS relies on this
    #define VK_DESCRIPTOR_SET_DEBUG_INFO
#endif
