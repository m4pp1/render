#pragma once
#include "stdafx.h"

class Material;
class ResourceParams;

Material* AssImpLoadMaterial(struct aiMaterial* data, const std::string& name, const ResourceParams& params);
