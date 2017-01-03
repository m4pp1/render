struct VSInput
{
    float2 vPosition    : POSITION;
    //float2 vTexCoord    : TEXCOORD0;
};

struct VSOutput
{
    float4 vPosition    : SV_POSITION;

    float2 vUV          : TEXCOORD0;
    //float2 vView        : TEXCOORD1;
};

void main( VSInput Input, out VSOutput Output)
{
    Output.vPosition = float4(Input.vPosition, 0, 1);
    //BODGE_ATTEMPT:Output.vPosition.xy *= 2.0f;
    //BODGE_ATTEMPT:Output.vPosition.xy -= 1.0f;

    // fudge for upside down textures
    Input.vPosition.y = -Input.vPosition.y;

    /*
    Output.vUV       = (Input.vPosition.xy + 1.0f) / 2.0f;
    Output.vView     = Input.vTexCoord;
    */
    Output.vUV = Input.vPosition.xy;

}
