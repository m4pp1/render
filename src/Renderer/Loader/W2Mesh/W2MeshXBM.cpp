// note: 
// - xbm files tend to only contain the lowest/lower level mips
// - higher level images are initially packed in the .w2mesh, 
//   but are extracted to png/dds etc during last pass of "wcc_lite.exe uncook"

#include "stdafx.h"
#include "Renderer/Loader/W2Mesh/W2MeshXBM.h"
#include "Renderer/Loader/W2Mesh/W2MeshCommon.h"
#ifdef _WINDOWS
#include <io.h>
#else
#include "System/FileSystem.h"
#endif

#include "RenderAPI/Core/Manager/TextureManager.h"

// ref CW2ENTMeshFileLoader::TEXTURE() but tbh little is taken from there
Texture* ProcessBitmapTexture(struct LoadContext& ctx, int savePos)
{
    u32 width, height;
    u8 residentMipIndex = 0;
    const char* compression;
    const char* dxt = NULL;

    PropertyHeader header;
    while (header.Load(ctx))
    {
        header = header;

        if (!strcmp(header.type, "Uint32"))
        {
            if (!strcmp(header.name, "width"))
            {
                fread(&width, sizeof(u32), 1, ctx.fin);
            }
            else if (!strcmp(header.name, "height"))
            {
                fread(&height, sizeof(u32), 1, ctx.fin);
            }
        }
        else if (!strcmp(header.type, "Uint8"))
        {
            if (!strcmp(header.name, "residentMipIndex"))
            {
                fread(&residentMipIndex, sizeof(u8), 1, ctx.fin);
            }
        }
        else if (!strcmp(header.type, "ETextureCompression"))
        {
            if (!strcmp(header.name, "compression"))
            {
                u16 compressionID;
                fread(&compressionID, sizeof(u16), 1, ctx.fin);

                compression = ctx.nameTable.strings[compressionID];

                if (!strcmp(compression, "TCM_DXTNoAlpha"))
                    dxt = "\x44\x58\x54\x31";
                else if (!strcmp(compression, "TCM_DXTAlpha"))
                    dxt = "\x44\x58\x54\x35";
                else if (!strcmp(compression, "TCM_NormalsHigh"))
                    dxt = "\x44\x58\x54\x35";
                else if (!strcmp(compression, "TCM_Normals"))
                    dxt = "\x44\x58\x54\x31";
                #if 0
                else if (!strcmp(compression, "TCM_NormalsGloss"))
                    dxt = "\x44\x58\x54\x31"; // guess based on detailmap_cloth_01.xbm which is dxt5 (clearly wrong)
                #endif
            }
        }

        fseek(ctx.fin, header.end, SEEK_SET);
    }

    int skipBytes = 2; // nb. CW2ENTMeshFileLoader::TEXTURE() simply skips 27 bytes

    if (dxt && !strcmp(dxt, "DXT1"))
        skipBytes += 15 * 8; // skip 15 macroblocks
    else if (dxt && !strcmp(dxt, "DXT5"))
        skipBytes += 3 * 16; // skip 3 macroblocks

    fseek(ctx.fin, skipBytes, SEEK_CUR); // would leave 0x100 bytes for a 128x128

    int fpos = ftell(ctx.fin);
    int size;

    fseek(ctx.fin, 0, SEEK_END);
    size = ftell(ctx.fin);
    fseek(ctx.fin, fpos, SEEK_SET);

#ifdef ANDROID // no compressed texture support, so just load anything
    TextureSetup textureSetup;
    std::string dummyFilename = FileSystem::GetAppDataPath() + "base/default.png";
    textureSetup.Init(dummyFilename.c_str());
    Texture* texture = TextureManager::Load(textureSetup);
    return texture;
#endif

    char tempFilename[L_tmpnam];
#ifdef _WINDOWS
    if (tmpnam_s(tempFilename))
#else
    std::string tempFilePath = FileSystem::GetTempPath();
    sprintf(tempFilename, "%sXXXXXX", tempFilePath.c_str());

    if (!mktemp(tempFilename))
#endif
    {
        assertm(false, "failed to create temporary file for texture %s", ctx.filename);
    }
    else
    {
#ifdef _WINDOWS
        strcat(tempFilename, ".dds");
#endif

        FILE* fout = fopen(tempFilename, "wb"); // TODO: needs review on android
        if (fout)
        {
            char ddsheader[] = "\x44\x44\x53\x20\x7C\x00\x00\x00\x07\x10\x0A\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x20\x00\x00\x00\x05\x00\x00\x00\x44\x58\x54\x31\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x08\x10\x40\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00";

            #if 0 // hackery to test output
            int blocks = (size - fpos) / 8;
            width = blocks * 4; height = 4;
            //width *= 8;
            #else
            // i'm assuming square textures here, which is a bit sloppy
            width = 4 << residentMipIndex;
            height = 4 << residentMipIndex;
            #endif

            fwrite(ddsheader, sizeof(ddsheader), 1, fout);
            fseek(fout, 0xc, SEEK_SET);

            fwrite(&height, sizeof(height), 1, fout);
            fseek(fout, 0x10, SEEK_SET);
            fwrite(&width, sizeof(width), 1, fout);

            fseek(fout, 0x1c, SEEK_SET);
            fwrite(&residentMipIndex, sizeof(residentMipIndex), 1, fout); // nb. only writes LSB

            fseek(fout, 0x54, SEEK_SET);
            fwrite(dxt, 4, 1, fout);
            fseek(fout, 128, SEEK_SET);

            int ddsSize = size - fpos;
            char* buf = new char[ddsSize];
            fread(buf, ddsSize, 1, ctx.fin);

            fwrite(buf, ddsSize, 1, fout);
            fclose(fout);

            delete[] buf;

            TextureSetup textureSetup;
            textureSetup.Init(tempFilename);
            Texture* texture = TextureManager::Load(textureSetup);
            remove(tempFilename);
            return texture;
        }

        assertm(false, "failed writing %s", tempFilename);
    }

    return NULL;
}
