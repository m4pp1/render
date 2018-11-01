#pragma once

class SceneObject;

const struct aiLight* FindLightInScene(const struct aiScene* srcScene, const struct aiString& name);
SceneObject* CreateLight(const struct aiNode* srcNode, const struct aiLight* srcLight);

// TODO: remove me
//void AssImpLoadLights(const struct aiScene* srcScene, SceneObject* attachObject);
