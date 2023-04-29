// not tested properly, wip

float power = 2.2f;

#region UICode
IntSliderControl Amount1 = 0; // [0,100] Slider 1 Description
#endregion

float ByteToFloat(byte b)
{
    return (float)b / 255.0f;
}

byte FloatToByte(float f)
{
    return (byte)(f * 255.0f);
}

byte InvGamma(byte b)
{
    float f = ByteToFloat(b);
    f = (float)Math.Pow(f, 2.2f);
    return FloatToByte(f);
}

void Render(Surface dst, Surface src, Rectangle rect)
{
    // Delete any of these lines you don't need
    Rectangle selection = EnvironmentParameters.SelectionBounds;
    int centerX = ((selection.Right - selection.Left) / 2) + selection.Left;
    int centerY = ((selection.Bottom - selection.Top) / 2) + selection.Top;
    ColorBgra primaryColor = EnvironmentParameters.PrimaryColor;
    ColorBgra secondaryColor = EnvironmentParameters.SecondaryColor;
    int brushWidth = (int)EnvironmentParameters.BrushWidth;

    ColorBgra currentPixel;
    for (int y = rect.Top; y < rect.Bottom; y++)
    {
        if (IsCancelRequested) return;
        for (int x = rect.Left; x < rect.Right; x++)
        {
            currentPixel = src[x,y];

            /* DODGY_NORMALIZE
            float r = ByteToFloat(currentPixel.R);
            float g = ByteToFloat(currentPixel.G);
            float b = ByteToFloat(currentPixel.B);
            r = (float)Math.Pow(r, power);
            g = (float)Math.Pow(g, power);
            b = (float)Math.Pow(b, power);
            //b = (float)Math.Sqrt( r*r + g*g); // we'd need to handle the sign for this to make sense
            currentPixel.R = FloatToByte(r);
            currentPixel.G = FloatToByte(g);
            currentPixel.B = FloatToByte(b);
            */
            currentPixel.R = InvGamma(currentPixel.R);
            currentPixel.G = InvGamma(currentPixel.G);
            currentPixel.B = InvGamma(currentPixel.B);

            dst[x,y] = currentPixel;
        }
    }
}
