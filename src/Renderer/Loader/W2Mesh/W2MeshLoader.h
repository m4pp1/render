#pragma once
#include "Renderer/Scene/Resources/ResourceParams.h"

class SceneObject;
class Material;
class Texture;
struct GenericMaterialSetup;

void ImportW2Mesh(const char* filename, const ResourceParams& params, SceneObject* attachObject);

// internal
bool ImportW2MIMaterial(const char* filename, const ResourceParams& params, GenericMaterialSetup& matSetup);
Texture* ImportXBM(const char* filename, const ResourceParams& params);
