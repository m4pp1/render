#include "stdafx.h"
#include "Renderer/Loader/W2Mesh/W2MeshCommon.h"

void NameTable::Load(FILE* fin, int stringChunkOffs, int stringChunkSize, int numFiles)
{
    // load array of asciiz strings
    fseek(fin, stringChunkOffs, SEEK_SET);
    buffer.resize(stringChunkSize);
    fread(&buffer[0], 1, stringChunkSize, fin);

    // populate strings[] from array
    for (char* b = &buffer[0]; b < &buffer[0] + stringChunkSize; ++b)
    {
        strings.push_back(b);
        b += strlen(b);
    }

    // populate files[] from strings[]
    for (size_t i = strings.size() - numFiles; i < strings.size(); ++i)
        files.push_back(strings[i]);
}

bool PropertyHeader::Load(const LoadContext& ctx)
{
    u16 u16name, u16type;
    fread(&u16name, 1, sizeof(u16), ctx.fin);
    fread(&u16type, 1, sizeof(u16), ctx.fin);

    if (u16name && u16name < ctx.nameTable.strings.size() &&
        u16type && u16type < ctx.nameTable.strings.size())
    {
        name = ctx.nameTable.strings[u16name];
        type = ctx.nameTable.strings[u16type];

        int pos = ftell(ctx.fin);
        fread(&size, 1, sizeof(s32), ctx.fin);
        end = pos + size;

        return true;
    }

    return false;
}

// Code from http://download.autodesk.com/us/maya/2009help/API/dds_float_reader_8cpp-example.html
// (granted, he's not using this version in halffloat.h any more)
float HalfToFloat(u16 val)
{
    const double two_pow_neg14 = pow(2.0, -14.0);

    float outValue = 0.0f;

    // Convert 16-value into a float...
    double h_mantissa = (float)(val & 1023); // Mantissa = low order 10  bits
    double h_exponent = (float)((val >> 10) & 31); // Exponent = next 5 bits
    unsigned int i_sign = (val >> 15) & 1; ; // Sign is the highest bit
    double h_sign = (i_sign == 0) ? 1.0 : -1.0;

    if (h_exponent != 30.0)
    {
        outValue = (float)(h_sign * pow(2.0, h_exponent - 15.0) * (1.0 + (h_mantissa / 1024.0)));
    }
    else
    {
        outValue = (float)(h_sign * pow(2.0, two_pow_neg14) * (h_mantissa / 1024.0));
    }

    return outValue;
}
