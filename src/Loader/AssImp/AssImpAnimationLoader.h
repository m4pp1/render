#pragma once

class Skeleton;
class MeshAnimator;

MeshAnimator* AssImpLoadAnimation(Skeleton* skeleton, const struct aiScene* srcScene);
