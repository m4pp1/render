// Name:
// Submenu:
// Author:
// Title:
// Version:
// Desc:
// Keywords:
// URL:
// Help:
#region UICode
IntSliderControl Amount1=0; //[0,100]Slider 1 Description
IntSliderControl Amount2=0; //[0,100]Slider 2 Description
IntSliderControl Amount3=0; //[0,100]Slider 3 Description
#endregion

const float g_startSand = 0.21f;
const float g_startGrass = 0.31f;
const float g_startRock = 0.56f;
const float g_startSnow = 0.875f;

const float g_widthSand  = (g_startGrass - g_startSand);
const float g_widthGrass = (g_startRock  - g_startGrass);
const float g_widthRock  = (g_startSnow  - g_startRock);

const float g_midSand  = g_startSand  + g_widthSand / 2.0f;
const float g_midGrass = g_startGrass + g_widthGrass / 2.0f;
const float g_midRock  = g_startRock  + g_widthRock / 2.0f;

const float g_transition = 0.1f;

float Ramp(float x, float mid, float width)
{
    float a = 1.0f - (Math.Abs(x - mid) / g_transition);
    float b = a + ((width * 0.5f) / g_transition);
    return Math.Max(0.0f, Math.Min(1.0f, b));
}

Byte LerpByte(Byte b0, Byte b1, float blend)
{
    float b = (float)b1 - (float)b0;
    return (Byte)(b * blend + (float)b0);
}

ColorBgra LerpColour(ColorBgra c0, ColorBgra c1, float blend)
{
    ColorBgra ret = ColorBgra.FromBgra(
        LerpByte(c0.R, c1.R, blend),
        LerpByte(c0.G, c1.G, blend),
        LerpByte(c0.B, c1.B, blend),
        LerpByte(c0.A, c1.A, blend));
    return ret;
}

ColorBgra colourSand = ColorBgra.FromBgr(255, 255, 0 );
ColorBgra colourGrass = ColorBgra.FromBgr(0, 255, 0 );
ColorBgra colourRock = ColorBgra.FromBgr( 255, 0, 0 );
ColorBgra colourSnow = ColorBgra.FromBgr( 255, 255, 255 );

void Render(Surface dst, Surface src, Rectangle rect)
{
    // Delete any of these lines you don't need
    Rectangle selection = EnvironmentParameters.GetSelection(src.Bounds).GetBoundsInt();
    int CenterX = ((selection.Right - selection.Left) / 2)+selection.Left;
    int CenterY = ((selection.Bottom - selection.Top) / 2)+selection.Top;
    ColorBgra PrimaryColor = (ColorBgra)EnvironmentParameters.PrimaryColor;
    ColorBgra SecondaryColor = (ColorBgra)EnvironmentParameters.SecondaryColor;
    int BrushWidth = (int)EnvironmentParameters.BrushWidth;

    ColorBgra CurrentPixel;
    for (int y = rect.Top; y < rect.Bottom; y++)
    {
        if (IsCancelRequested) return;
        for (int x = rect.Left; x < rect.Right; x++)
        {
            CurrentPixel = src[x,y];
            
            float h = (float)CurrentPixel.R / 255.0f;
            float maxHeight = (float)146 / (float)255;
            h /= maxHeight;
            
            float blendSand = Ramp(h, g_midSand, g_widthSand);
            float blendGrass = Ramp(h, g_midGrass, g_widthGrass);
            float blendRock = Ramp(h, g_midRock, g_widthRock);
            float blendSnow = Ramp(h, 1.0f, (1.0f - g_startSnow) * 2.0f);
            
            if (h < g_startGrass - g_transition)
                CurrentPixel = colourSand;
            else if (h < g_startRock - g_transition)
                CurrentPixel = LerpColour(colourSand, colourGrass, 1.0f - blendSand);
            else if (h < g_startSnow - g_transition)
                CurrentPixel = LerpColour(colourGrass, colourRock, 1.0f - blendGrass);
            else
                CurrentPixel = LerpColour(colourRock, colourSnow, 1.0f - blendRock);
            
            // TODO: Add pixel processing code here
            // Access RGBA values this way, for example:
            // CurrentPixel.R = PrimaryColor.R;
            // CurrentPixel.G = PrimaryColor.G;
            // CurrentPixel.B = PrimaryColor.B;
            // CurrentPixel.A = PrimaryColor.A;
            dst[x,y] = CurrentPixel;
        }
    }
}
