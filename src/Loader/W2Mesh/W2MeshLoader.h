#pragma once

class SceneObject;
class Material;
class Texture;

void ImportW2Mesh(const char* filename, SceneObject* attachObject);

// internal
Material* ImportW2MIMaterial(const char* filename);
Texture* ImportXBM(const char* filename);
