#define BLEND
//#define USE_FIXED_CASCADE_DISTANCES

#ifdef USE_SHADOWS

#ifdef CASCADING_SHADOW_MAPS
VK_BINDING(LightingDescriptorSetBinding_ShadowMapTexture, DescriptorSet_Lighting) Texture2DArray	g_shadowTexture : register(t15);
#else
VK_BINDING(LightingDescriptorSetBinding_ShadowMapTexture, DescriptorSet_Lighting) Texture2D			g_shadowTexture : register(t15);
#endif

VK_BINDING(LightingDescriptorSetBinding_ShadowMapSampler, DescriptorSet_Lighting) SamplerState		g_shadowSampler : register(s15);

#ifdef CASCADING_SHADOW_MAPS // initial fairly shonky blending; conditionals aren't great
void CalculateBlends(DeviceMultiLightData multiLightData, float d, out float blends[4])
{
	float origD = d;

#ifdef USE_FIXED_CASCADE_DISTANCES
	float peak0 = multiLightData.g_shadowGlobals.m_fixedCascadeDistances.x;
	float peak1 = multiLightData.g_shadowGlobals.m_fixedCascadeDistances.y;
	float peak2 = multiLightData.g_shadowGlobals.m_fixedCascadeDistances.z;
	float peak3 = multiLightData.g_shadowGlobals.m_fixedCascadeDistances.w;
#else
	float peak0 = multiLightData.g_shadowGlobals.m_cascadeDistances.x;
	float peak1 = multiLightData.g_shadowGlobals.m_cascadeDistances.y;
	float peak2 = multiLightData.g_shadowGlobals.m_cascadeDistances.z;
	float peak3 = multiLightData.g_shadowGlobals.m_cascadeDistances.w;
#endif

	//d = max(d, peak0);
	d = min(d, peak3);

	//
#ifdef BLEND
	// the clip ranges we use when generating the cascades are key here
	// - we should only attempt to use a cascade which fits the z range, any attempt to sample outside that range will fail
	//   ie. if m_cascadeDistances[0] is 2, and our distance is 3 we must not use cascade 0 at all (even in a blend).
	// - granted the transition regions should probably not be the entire span of the cascade (which reduces shadow quality), 
	//   but at least this shouldn't produce errors
	if (d < peak0)
	{
		float t = (d / peak0);

		blends[0] = 1 - t;
		blends[1] = t;
		blends[2] = 0;
		blends[3] = 0;
	}
	else if (d < peak1)
	{
		float t = (d - peak0) / (peak1 - peak0);

		blends[0] = 0;
		blends[1] = 1 - t;
		blends[2] = t;
		blends[3] = 0;
	}
	else if (d < peak2)
	{
		float t = (d - peak1) / (peak2 - peak1);

		blends[0] = 0;
		blends[1] = 0;
		blends[2] = 1 - t;
		blends[3] = t;
	}
	else
	{
		blends[0] = 0;
		blends[1] = 0;
		blends[2] = 0;
		blends[3] = 1;
	}

#elif 1 // messed up values from this morning, d can never be <peak0 due to max(). edit: now it can
	blends[0] = blends[1] = blends[2] = blends[3] = 0;
	if (origD < peak0)
		blends[0] = 1;
	else if (d < peak1)
		blends[1] = 1;
	else if (d < peak2)
		blends[2] = 1;
	else
		blends[3] = 1;
#else // fixed
	blends[0] = blends[1] = blends[2] = blends[3] = 0;
	if (d < peak1)
		blends[0] = 1;
	else if (d < peak2)
		blends[1] = 1;
	else if (d < peak3)
		blends[2] = 1;
	else // clearly this can't happen
		blends[3] = 1;
#endif

}
#endif

float CalculateShadow(DeviceMultiLightData multiLightData, float3 vPositionView, out float2 outShadowUV, out float4 shadowBlends, out float4 vPositionLight)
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

	//
#ifdef CASCADING_SHADOW_MAPS // try using scene depth
	float blends[4];
	{
		#if 1 // TODO: should only use this when we're freezing the view matrix (some kind of ifdef)
		float4 vPositionView4 = float4(vPositionView, 1.0f);
		float4 vPositionWorld = mul(vPositionView4, g_mInvView); // transform from camera view space back to world space
		vPositionLight = mul(vPositionWorld, multiLightData.g_shadowGlobals.m_frozenViewMatrix); // transform from world space to frozen viewspace
		#elif 0 // use m_viewSpaceHitPos
		vPositionLight.xyz = vPositionView - multiLightData.g_shadowGlobals.m_viewSpaceHitPos;
		vPositionLight.w = 1.0f;
		#else
		vPositionLight.xyz = vPositionView;
		#endif

		#if 1
		float d = vPositionLight.z;
		#else
		float d = length(vPositionLight.xyz);
		#endif

		#ifdef USE_FIXED_CASCADE_DISTANCES
		#else
		d -= multiLightData.g_shadowGlobals.m_cascadeDepthBias;
		#endif

		CalculateBlends(multiLightData, d, blends);
	}
#endif

	// it's technically cheaper to transform the original worldspace vertex into light viewproj space
	// then pass it accross in v2p, but i'd rather aim for having support for multiple shadows

	float4 vPositionView4 = float4(vPositionView, 1.0f);
	float4 vPositionWorld = mul(vPositionView4, g_mInvView);
	float totalShadow = 0;

#if defined(CASCADING_SHADOW_MAPS) && 0
	// stomp on previous calculations
	// - use depth from first cascade
	// - then subtract the depth we rendered that cascade at
	// - this should produce our total distance
	{
		matrix shadowMatrix = shadowLight.m_shadowMatrix[0];
		float4 vPositionLight = mul(vPositionWorld, shadowMatrix);
		d = vPositionLight.z;
		d -= multiLightData.g_shadowGlobals.m_cascadeDistances.x;
	}

	CalculateBlends(multiLightData, d, blends);
#endif

#ifdef CASCADING_SHADOW_MAPS
	//int i = 3; blends[3] = 1;
	for (int i = 0; i < NumCascades; ++i)
#else
	int i = 0;
#endif
	{
		matrix shadowMatrix = shadowLight.m_shadowMatrix[i];
		float4 vPositionLight = mul(vPositionWorld, shadowMatrix);

		// perspective divide, output in clip space (-1 .. 1)
		float3 vProj = vPositionLight.xyz / vPositionLight.w;

		// NDC (0..1)
		float2 shadowUV = vProj.xy;
		shadowUV.y *= -1.0f;
		shadowUV = shadowUV * 0.5f + 0.5f;

		// sample
		#ifdef CASCADING_SHADOW_MAPS
		float shadowDepth = g_shadowTexture.Sample(g_shadowSampler, float3(shadowUV, (float)i)).r;
		#else
		float shadowDepth = g_shadowTexture.Sample(g_shadowSampler, shadowUV).r;
		#endif

		// checks
		float shadow = ((vProj.z - bias) > shadowDepth) ? 1.0f : 0.0f;

		// fix for sampling past the depth of the shadow volume (xy are handled by sampler's border clamp)
		if (vProj.z > 1.0f)
			shadow = 0.0f;

		// debug
		outShadowUV = shadowUV;

		//
		#ifdef CASCADING_SHADOW_MAPS
		float blend = blends[i];
		#else
		float blend = 1.0f;
		#endif

		totalShadow += shadow * blend;

		//totalShadow = shadowDepth; // #SHOW_SHADOWDEPTH_HACK
	}

	totalShadow *= multiLightData.g_shadowGlobals.m_shadowStrength;

#ifdef CASCADING_SHADOW_MAPS
	shadowBlends.x = blends[0];
	shadowBlends.y = blends[1];
	shadowBlends.z = blends[2];
	shadowBlends.w = blends[3];
#else
	shadowBlends = float4(1, 0, 0, 0);
#endif

	return totalShadow;
}
#endif
