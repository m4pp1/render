#pragma once
#include "stdafx.h"
#include "System/Types.h"

class ResourceParams;
class SceneObject;

struct NameTable
{
    std::vector<char>   buffer;
    std::vector<char*>  strings;
    std::vector<char*>  files;

    void Load(FILE* fin, int stringChunkOffs, int stringChunkSize, int numFiles);
};

//
struct LoadContext
{
    const char*     filename;
    FILE*           fin;
    NameTable       nameTable;
    const ResourceParams* resourceParams;
    SceneObject*    attachObject;
};

//
struct ContentChunkHeader
{
    u16             dataType;
    char            pad[6];
    int             size;
    int             offset;
    char            pad2[8];
};

// bool CW3ENTMeshFileLoader::ReadPropertyHeader(io::IReadFile* file, SPropertyHeader& propHeader)
struct PropertyHeader
{
    char*           name;
    char*           type;
    s32             size;
    u32             end;

    bool Load(const LoadContext& ctx);
};

float HalfToFloat(u16 val);
