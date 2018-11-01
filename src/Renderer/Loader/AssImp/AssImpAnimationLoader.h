#pragma once

class Skeleton;
class AnimationSet;

AnimationSet* AssImpLoadAnimationSet(Skeleton* skeleton, const struct aiScene* srcScene);
