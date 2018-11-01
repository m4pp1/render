#pragma once
#include "stdafx.h"

class SceneObject;
class ResourceParams;

void AssImpLoadScene(const char* filename, const ResourceParams& params, SceneObject* attachObject);
