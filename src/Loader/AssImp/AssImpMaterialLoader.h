#pragma once
#include "stdafx.h"

class Material;

Material* AssImpLoadMaterial(struct aiMaterial* data, const std::string& name);
