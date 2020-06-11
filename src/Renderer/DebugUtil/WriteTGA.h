// thanks: http://www.paulbourke.net/dataformats/tga/
#include "stdafx.h"

#pragma pack(push,1)
struct TGAHeader
{
    char  idlength;
    char  colourmaptype;
    char  datatypecode;
    short int colourmaporigin;
    short int colourmaplength;
    char  colourmapdepth;
    short int x_origin;
    short int y_origin;
    short width;
    short height;
    char  bitsperpixel;
    char  imagedescriptor;
};
#pragma pack(pop)

inline void WriteTGA(const char* filename, const void* bytes, const int width, const int height, const int bitsPerPixel)
{
    FILE* fout;
    if (!fopen_s(&fout, filename, "wb"))
    {
        TGAHeader tga = { 0 };
        tga.datatypecode = 2; // uncompressed rgb
        tga.width = width;
        tga.height = height;
        tga.bitsperpixel = bitsPerPixel;

        size_t bytesPerPixel = bitsPerPixel / 8;
        size_t size = width * height * bytesPerPixel;
        fwrite(&tga, sizeof(tga), 1, fout);
        fwrite(bytes, size, 1, fout);

        fclose(fout);
    }
}
