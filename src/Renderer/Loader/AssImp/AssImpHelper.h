#pragma once
#include "stdafx.h"

glm::matrix AssImpGetNodeLocalMatrix(const struct aiNode* srcNode);
glm::matrix AssImpGetNodeWorldMatrix(const struct aiNode* srcNode);
