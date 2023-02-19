#pragma once
#include "stdafx.h"
#include <glslang/Public/ShaderLang.h>

struct CompileOptions
{
    const char* filename;
    EShLanguage language;
    const char* definesString;
    const char* entryPoint;
    bool optimise;
    bool debug;
};

char* CompileGLSL(const CompileOptions& compileOptions, size_t& size);
