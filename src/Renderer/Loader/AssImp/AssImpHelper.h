#pragma once
#include "stdafx.h"

DirectX::XMMATRIX AssImpGetNodeLocalMatrix(const struct aiNode* srcNode);
DirectX::XMMATRIX AssImpGetNodeWorldMatrix(const struct aiNode* srcNode);
