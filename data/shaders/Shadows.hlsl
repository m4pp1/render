#define BLEND

//#define DEBUG_RETURN_VIEWSPACE_DEPTH

#ifdef USE_SHADOWS

#ifdef CASCADING_SHADOW_MAPS
VK_BINDING(LightingDescriptorSetBinding_ShadowMapTexture, DescriptorSet_ViewLighting) Texture2DArray	g_shadowTexture : register(t15);
#else
VK_BINDING(LightingDescriptorSetBinding_ShadowMapTexture, DescriptorSet_ViewLighting) Texture2D			g_shadowTexture : register(t15);
#endif

VK_BINDING(LightingDescriptorSetBinding_ShadowMapSampler, DescriptorSet_ViewLighting) SamplerState		g_shadowSampler : register(s15);

#ifdef CASCADING_SHADOW_MAPS // initial fairly shonky blending; conditionals aren't great

// the clip ranges we use when generating the cascades are key here
// - we should only attempt to use a cascade which fits the z range, any attempt to sample outside that range will fail
//   ie. if m_cascadeDistances[0] is 2, and our distance is 3 we must not use cascade 0 at all (even in a blend).
// - granted the transition regions should probably not be the entire span of the cascade (which reduces shadow quality), 
//   but at least this shouldn't produce errors
// note that this blending maths is quite elegantly avoided by 
// - https://learn.microsoft.com/en-us/windows/win32/dxtecharts/cascaded-shadow-maps ->
//   https://github.com/walbourn/directx-sdk-samples/blob/main/CascadedShadowMaps11/RenderCascadeScene.hlsl
//   see "float4 fComparison = ( vCurrentPixelDepth > m_fCascadeFrustumsEyeSpaceDepthsFloat[0]);"
//   which does it in a single 'float4' blend, ie. running a parallel compare, followed by a dot()
void CalculateBlends(DeviceMultiLightData multiLightData, float d, out float blends[4])
{
	float peak0 = multiLightData.g_shadowGlobals.m_cascadeDistances.x;
	float peak1 = multiLightData.g_shadowGlobals.m_cascadeDistances.y;
	float peak2 = multiLightData.g_shadowGlobals.m_cascadeDistances.z;
	float peak3 = multiLightData.g_shadowGlobals.m_cascadeDistances.w;

#ifdef BLEND // blend between samples, this helps smooth the transition between cascade boundaries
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
#else // this uses absolute banding. tbh this can look better than the above, because more pixels use the highest quality cascade
	blends[0] = blends[1] = blends[2] = blends[3] = 0;
	if (d < peak0)
		blends[0] = 1;
	else if (d < peak1)
		blends[1] = 1;
	else if (d < peak2)
		blends[2] = 1;
	else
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

	float4 vPositionView4 = float4(vPositionView, 1.0f);
	float4 vPositionWorld = mul(vPositionView4, g_mInvView); // transform from camera view space back to world space

	//
	vPositionLight.xyz = vPositionView;
	vPositionLight.w = 1;
#ifdef CASCADING_SHADOW_MAPS // try using scene depth
	float blends[4];
	{
		#if 1 // TODO: should only use this when we're freezing the view matrix (some kind of ifdef)
		vPositionLight = mul(vPositionWorld, multiLightData.g_shadowGlobals.m_frozenViewMatrix); // transform from world space to frozen viewspace
		#endif

		#if 1 // use viewspace depth value directly
		float d = vPositionLight.z;
		#else // use viewspace distance from pixel we're rendering
		float d = length(vPositionLight.xyz);
		#endif

		#ifdef DEBUG_RETURN_VIEWSPACE_DEPTH
		outShadowUV = float2(0, 0);
		shadowBlends = float4(0, 0, 0, 0);
		return d;
		#endif

		#ifdef USE_FIXED_CASCADE_DISTANCES
		#else
		d -= multiLightData.g_shadowGlobals.m_cascadeDepthBias;
		#endif

		CalculateBlends(multiLightData, d, blends);
	}
#endif

	// notes: 
	// - we could generate the shadowmap UVs in the vertex shader instead of calculating it per-pixel here.
	//   that would be cheaper, but it's a faff passing them all over if you have to assign them all semantics in the v2p (which seems to be the case for vulkan).
	// - nvidia's cascaded_shadow_maps sample code uses shadow2DArray(), 
	//   you pass the depth you are comparing against in the uv's .w and it does the compare for you
	// - i'm assuming pcf filtering can go here
	float totalShadow = 0;

#ifdef CASCADING_SHADOW_MAPS
	//int i = 3; blends[3] = 1;
	for (int i = 0; i < NumCascades; ++i)
#else
	int i = 0;
#endif
	{
		// calculate light-space position of current pixel
		matrix shadowMatrix = shadowLight.m_shadowMatrix[i];
		float4 vPositionLight = mul(vPositionWorld, shadowMatrix);

		// perspective divide, output in clip space (-1 .. 1)
		float3 vProj = vPositionLight.xyz / vPositionLight.w;

		// convert to NDC space (0..1)
		// note: it's possible to put this into the shadow matrix and remove this logic
		float2 shadowUV = vProj.xy;
		shadowUV.y *= -1.0f;
		shadowUV = shadowUV * 0.5f + 0.5f;

		// sample shadowmap
		#ifdef CASCADING_SHADOW_MAPS
		float shadowDepth = g_shadowTexture.Sample(g_shadowSampler, float3(shadowUV, (float)i)).r;
		#else
		float shadowDepth = g_shadowTexture.Sample(g_shadowSampler, shadowUV).r;
		#endif

		// compare our lightspace projected value, with the value in the shadowmap
		float shadow = ((vProj.z - bias) > shadowDepth) ? 1.0f : 0.0f;

		// fix for sampling past the depth of the shadow volume (xy are handled by sampler's border clamp)
		if (vProj.z > 1.0f)
			shadow = 0.0f;

		// accumulate/set (binary) shadow value
		#ifdef CASCADING_SHADOW_MAPS
		float blend = blends[i];
		#else
		float blend = 1.0f;
		#endif

		totalShadow += shadow * blend;

		// debug output (obviously makes less sense for csm if we're generating all cascades)
		outShadowUV = shadowUV;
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
