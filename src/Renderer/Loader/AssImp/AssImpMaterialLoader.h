#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

class Material;
class ResourceParams;

Material* AssImpLoadMaterial(struct aiMaterial* data, const std::string& name, const ResourceParams& params, ShaderDefineVector& fragShaderDefines);
