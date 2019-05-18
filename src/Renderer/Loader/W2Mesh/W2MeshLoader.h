#pragma once
#include "Renderer/Scene/Resources/ResourceParams.h"

class SceneObject;
class Material;
class Texture;

void ImportW2Mesh(const char* filename, const ResourceParams& params, SceneObject* attachObject);

// internal
Material* ImportW2MIMaterial(const char* filename, const ResourceParams& params);
Texture* ImportXBM(const char* filename, const ResourceParams& params);
