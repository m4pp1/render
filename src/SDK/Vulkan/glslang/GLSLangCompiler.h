#pragma once
#include "stdafx.h"
#include <glslang/public/ShaderLang.h>

const std::vector<unsigned int> CompileGLSL(const char* filename, EShLanguage language, const char* definesString);
