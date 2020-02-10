#pragma once
#include "stdafx.h"
#include <glslang/public/ShaderLang.h>

struct CompileOptions
{
    const char* filename;
    EShLanguage language;
    const char* definesString;
    const char* entryPoint;
    bool optimise;
};

char* CompileGLSL(const CompileOptions& compileOptions, size_t& size);
