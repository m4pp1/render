#include "stdafx.h"
#include "Renderer/Scene/Scene.h"
#include "System/ConfigFile.h"

class PlaceholderCullableObjects
{
public:
    PlaceholderCullableObjects(Scene& scene, const ConfigFile& config)
    {
        const ConfigFile::Section* landscapeSection = config.GetSection("landscape");
        const char* cullableFilename = landscapeSection->GetValue("cullable"); // TODO: these should be meshes in the main .sample file

        if (!cullableFilename)
            return; // hopefully class is obsolete now

        // from default POV, these are
        glm::vec3 pos[] =
        {
            { +5, 0, +5 },  // top left
#if 1
            { +5, 0, -5 },  // top right
            { -5, 0, +5 },  // bottom left
            { -5, 0, -5 },  // bottom right
#endif
        };

        const char* name[] =
        {
            "TL",
            "TR",
            "BL",
            "BR",
        };

        float cullDist = 20.0f;
        float fadeDist = 10.0f;

        for (int i = 0; i < ARRAY_SIZE(pos); ++i)
        {
            ResourceParams params;
            params.SetFlags(ResourceParams::LoadFlags_ForceTransparent | ResourceParams::LoadFlags_ForceBackfaceCulling | ResourceParams::LoadFlags_StripTexturePaths);
            params.AddPixelShaderDefine(ShaderDefine("OBJECT_FADE", ""));

            SceneObject* object = scene.Import(cullableFilename, params);
            object->SetCullAndFadeDistances(cullDist, fadeDist);

            glm::matrix matrix = glm::translate(pos[i]);
            object->SetLocalMatrix(matrix);
        }
    }

    void Update()
    {
    }
};
