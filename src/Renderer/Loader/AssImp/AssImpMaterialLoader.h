#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

class Material;
class ResourceParams;
struct GenericMaterialSetup;

void AssImpLoadMaterial(struct aiMaterial* data, const std::string& name, const ResourceParams& params, GenericMaterialSetup& materialSetup);
