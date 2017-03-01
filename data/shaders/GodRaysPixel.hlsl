Texture2D    g_colourTexture : register(t0);
SamplerState g_colourSampler : register(s0);

Texture2D    g_maskTexture   : register(t1);
SamplerState g_maskSampler   : register(s1);

cbuffer cbEffect : register(b4)
{
    float2      g_screenLightPos;
    float       g_exposure;
    float       g_padding;
    float3      g_colour;
};

struct PS_INPUT
{
    float4  pos : SV_POSITION;
    float2  uv  : TEXCOORD0;
};

float4 main(PS_INPUT Input) : SV_TARGET
{
    // magic numbers!
    int NUM_SAMPLES = 100;
    float decay = 0.96815;
    float exposure = 0.2;
    float density = 0.926;
    float weight = 0.58767;

    float2 texCoord = Input.uv;

    // Calculate vector from pixel to light source in screen space.  
    half2 deltaTexCoord = (texCoord - g_screenLightPos.xy);

    // Divide by number of samples and scale by control factor.  
    deltaTexCoord *= 1.0f / (float)NUM_SAMPLES * density;

    // Store initial sample.
    float3 color = g_maskTexture.Sample(g_maskSampler, texCoord).rgb;

    // Set up illumination decay factor.  
    half illuminationDecay = 1.0f;

    // Evaluate summation from Equation 3 NUM_SAMPLES iterations.  
    for (int i = 0; i < NUM_SAMPLES; i++)
    {
        // Step sample location along ray.  
        texCoord -= deltaTexCoord;

        // Retrieve sample at new location.  
        float3 samp = g_maskTexture.Sample(g_maskSampler, texCoord).rgb;

        // Apply sample attenuation scale/decay factors.  
        samp *= illuminationDecay * weight;

        // Accumulate combined color.  
        color += samp;

        // Update exponential decay factor.  
        illuminationDecay *= decay;
    }

    // Output final color with a further scale control factor.  
    float4 output = float4(color * g_exposure, 1);
    output.rgb *= g_colour;

    // for now: add original texture. later will be additive blend
    output += g_colourTexture.Sample(g_colourSampler, Input.uv);
    return output;
}
