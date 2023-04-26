// quick and dirty exr auto-level
//
// - exr files i've grabbed don't use full 0..1 range
//   this means things like xnview's converter produce very blocky output
// - obviously tga output is terrible, but it's easy to save
//   convert manually to something with a nice compression ratio

#define  _CRT_SECURE_NO_WARNINGS

#include <stdio.h>

#include "WriteTGA.h"

#define TINYEXR_IMPLEMENTATION
#include "contrib/tinyexr.h"

int main()
{
    const char* inputFilename = "input/Rocky Land and Rivers/Height Map.exr";
    const char* outputFilename = "HeightMap.tga";

    float* raw; // width * height * RGBA
    int width;
    int height;
    const char* err = NULL; // or nullptr in C++11

    int ret = LoadEXR(&raw, &width, &height, inputFilename, &err);
    if (ret != TINYEXR_SUCCESS)
    {
        if (err)
        {
            fprintf(stderr, "ERR : %s\n", err);
            FreeEXRErrorMessage(err); // release memory of error message.
        }
    }
    else
    {
        size_t bufSize = width * height * 4;

        float fmin = FLT_MAX;
        float fmax = FLT_MIN;

        for (float* buf = raw; buf < raw + bufSize; ++buf)
        {
            fmin = std::min(fmin, *buf);
            fmax = std::max(fmax, *buf);
        }

        if (unsigned char* coutbuf = (unsigned char*)malloc(bufSize))
        {
            float* fin = raw;
            int o = 0;
            for (unsigned char* cout = coutbuf; cout < coutbuf + bufSize; ++cout, ++fin, ++o)
            {
                float f = *fin;
                f = (f - fmin) / (fmax - fmin);

                unsigned char c = (unsigned char)(f * 255.0f);

                if ((o & 3) == 3)
                    c = 255; // alpha fudge

                *cout = c;
            }

            WriteTGA(outputFilename, coutbuf, width, height, 32);
        }

        free(raw); // release memory of image data
    }

    printf("Hello World!\n");
    return 0;
}
