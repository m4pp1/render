#include "stdafx.h"
#include "Renderer/Scene/Scene.h"

class PlaceholderCullableObjects
{
public:
    PlaceholderCullableObjects(Scene& scene)
    {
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
            params.SetFlags(ResourceParams::LoadFlags_ForceTransparent | ResourceParams::LoadFlags_ForceBackfaceCulling);
            params.AddPixelShaderDefine(ShaderDefine("OBJECT_FADE", ""));

            SceneObject* object = scene.Import("models/cube/normal/cube.fbx", params);
            object->SetCullAndFadeDistances(cullDist, fadeDist);

            glm::matrix matrix = glm::translate(pos[i]);
            object->SetLocalMatrix(matrix);
        }
    }

    void Update()
    {
    }
};
