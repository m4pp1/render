#pragma once
#include "stdafx.h"

class ConfigFile;
struct GenericMaterialSetup;

void MaterialPatch(const ConfigFile& configFile, GenericMaterialSetup& materialSetup);
