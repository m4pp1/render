#ifdef USE_SHADOWS
VK_BINDING(LightingDescriptorSetBinding_ShadowMapTexture, DescriptorSet_Lighting) Texture2D    g_shadowTexture       : register(t14); // lol idk where bindings in other sets start from
VK_BINDING(LightingDescriptorSetBinding_ShadowMapSampler, DescriptorSet_Lighting) SamplerState g_shadowCustomSampler : register(s15); // nb. can't use same texture slot due to custom params

float CalculateShadow(DeviceMultiLightData multiLightData, float3 vPositionView, Texture2D shadowTexture, SamplerState shadowSampler, out float2 outShadowUV)
{
	LightData shadowLight = multiLightData.g_lights[0];

	// bias for "shadow acne" - https://learnopengl.com/Advanced-Lighting/Shadows/Shadow-Mapping
	float magic = 0.01f; // we seem to have significant scale differences compared to samples
#if 1
	const float bias = multiLightData.g_shadowGlobals.m_shadowBias * magic;
#elif 0
	const float bias = 0;
#else
	const float scale = 0.05f * magic;
	const float limit = 0.005f * magic;
	const float bias = max(scale * (1.0 - dot(normal, shadowLight.m_vLightPosDir)), limit);
#endif

	// it's technically cheaper to transform the original worldspace vertex into light viewproj space
	// then pass it accross in v2p, but i'd rather aim for having support for multiple shadows

	float4 vPositionView4 = float4(vPositionView, 1.0f);
	float4 vPositionWorld = mul(vPositionView4, g_mInvView);
	float4 vPositionLight = mul(vPositionWorld, shadowLight.m_shadowMatrix);
	// perspective divide, output in clip space (-1 .. 1)
	float3 vProj = vPositionLight.xyz / vPositionLight.w;
	// NDC (0..1)
	float2 shadowUV = vProj.xy;
	shadowUV.y *= -1.0f;
	shadowUV = shadowUV * 0.5f + 0.5f;
	// sample
	float shadowDepth = shadowTexture.Sample(shadowSampler, shadowUV).r;
	float shadow = ((vProj.z - bias) > shadowDepth) ? 1.0f : 0.0f;
	// fix for sampling past the depth of the shadow volume (xy are handled by sampler's border clamp)
	if (vProj.z > 1.0f)
		shadow = 0.0f;

	// debug
	outShadowUV = shadowUV;

	return shadow;
}
#endif
