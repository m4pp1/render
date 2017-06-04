#pragma once

class SceneObject;
class Material;

void ImportW2Mesh(const char* filename, SceneObject* attachObject);

// internal
Material* ImportW2MIMaterial(const char* filename);
