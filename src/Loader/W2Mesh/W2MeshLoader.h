#pragma once
#include "Resources/ResourceParams.h"

class SceneObject;
class Material;
class Texture;

void ImportW2Mesh(const char* filename, const ResourceParams& params, SceneObject* attachObject);

// internal
Material* ImportW2MIMaterial(const char* filename);
Texture* ImportXBM(const char* filename);
