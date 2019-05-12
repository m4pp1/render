#include "LightingStructs.hlsl"

[[vk::push_constant]] cbuffer pc
{
    matrix      g_modelView;
    LightData   g_light;
};
