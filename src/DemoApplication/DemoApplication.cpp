// concrete Application class for demo

#include "stdafx.h"

//#define GLOBAL_POS_LIGHT // this define has to go before we include DefaultGlobalLights.h

#include "DemoApplication/DemoApplication.h"
#include "DemoApplication/SkySphere.h"
#include "DemoApplication/StubPass.h"
#include "System/ConfigFile.h"
#include "RenderAPI/DeviceOptions.h"
#include "RenderAPI/Core/DebugUtil/DebugQueue.h"
#include "Renderer/Scene/Object/MeshSceneObject.h"
#include "Renderer/Mesh/Mesh.h"

#ifdef ANDROID
#include "System/Android/AndroidApplicationInitData.h"
#endif

float ambient = 0.2f; // note: overridden by Sample

//#define USE_STUB_PASS // nb. need to comment CameraView::DebugRender() out of DebugGraphNode
//#define SKINANDBONES_REF_TEST
//#define TERRAIN_TEST_GOD_RAYS
//#define TERRAIN_TEST_WATER_EDGE
//#define TERRAIN_TEST_CLEAR_BACKGROUND // generally we can avoid the clear as we'll write all pixels, but clearing is good if using wireframe. ideally we could adjust passes
//#define DEBUG_RENDER_UNIT_CUBE

#define USE_INTEL_SSAO
#ifndef USE_INTEL_SSAO
    #define USE_LEGACY_SSAO
#endif

#define USE_TAA

Application* gApplication = new RenderApplication;
const char* gIniFilename = "options.ini";

RenderApplication::RenderApplication() 
    : Application()
{
#ifdef ANDROID
    m_options.m_deferred = false; // off by default for now
    m_options.m_tiledLighting = false;
    m_options.m_postProc = false; // needs debugging ;P
    m_options.m_halfRes = true;
    m_options.m_shadows = false;
#endif

    m_applicationOptions.push_back(ApplicationOption("windowed", "Windowed", m_options.m_windowed));
    m_applicationOptions.push_back(ApplicationOption("culling", "Object culling", m_options.m_culling));
    m_applicationOptions.push_back(ApplicationOption("deferred", "Deferred rendering", m_options.m_deferred));
    m_applicationOptions.push_back(ApplicationOption("tiled_lighting", "Tiled lighting", m_options.m_tiledLighting));
    m_applicationOptions.push_back(ApplicationOption("halfres", "Half-resolution", m_options.m_halfRes));
    m_applicationOptions.push_back(ApplicationOption("postproc", "Post-process", m_options.m_postProc));
    m_applicationOptions.push_back(ApplicationOption("shadows", "Shadows", m_options.m_shadows));
    m_applicationOptions.push_back(ApplicationOption("extraDeferredLights", "Extra deferred lights", m_options.m_extraDeferredLights));
    m_applicationOptions.push_back(ApplicationOption("terrainWater", "Terrain water", m_options.m_terrainWater));
}

void RenderApplication::LoadConfig()
{
    FileSystem::Init();
    LoadOptions(m_chosenSample);
}

void RenderApplication::LoadOptions(int& defaultSample)
{
    m_chosenSample = 0;

    m_iniFilename = (FileSystem::GetTempPath() + gIniFilename);

    ConfigFile reader(m_iniFilename.c_str());
    if (const ConfigFile::Section* section = reader.GetSection("main"))
    {
        if (const char* value = section->GetValue("sample"))
            m_chosenSample = atoi(value); // m_samples[] not populated yet, so don't validate now

        for (ApplicationOption& option : m_applicationOptions)
            section->GetBool(option.m_arg, option.m_state);

        // for startup issues, hack options here
    }
}

void RenderApplication::SaveOptions()
{
    assert(m_iniFilename.size());
    FILE* fout = fopen(m_iniFilename.c_str(), "wt");
    if (fout)
    {
        fprintf(fout, "[main]\n");
        fprintf(fout, "sample=%d\n", m_chosenSample);

        // options
        for (ApplicationOption& option : m_applicationOptions)
            fprintf(fout, "%s=%d\n", option.m_arg, option.m_state);

        fclose(fout);
    }
}

void RenderApplication::GatherSamples(std::vector<std::string>& samples, int& defaultSample)
{
    struct RecursiveWalker
    {
        static void Visit(const std::string& path, std::vector<Sample>& outSamples)
        {
            if (FileSystem::DirIter* iter = FileSystem::CreateDirIter())
            {
                FileSystem::DirIter::File file;
                while (iter->Next(file))
                {
                    const char* ext = strrchr(file.m_name.c_str(), '.');

                    if (file.m_isDir)
                    {
                        if (file.m_name[0] != '.') // skip . and .., but also skips .git
                        {
                            std::string newPath;
                            if (path.length())
                                newPath = path + "/";
                            newPath += file.m_name;

                            bool bOk = FileSystem::PushCWD(file.m_name);
                            assert(bOk);
                            Visit(newPath, outSamples);
                            FileSystem::PopCWD();
                        }
                    }
                    else if (ext && !strcmp(ext, ".sample"))
                    {
                        AddSample(path, file.m_name, outSamples);
                    }
                }
            }
        }

        static void AddSample(const std::string& path, const std::string& name, std::vector<Sample>& outSamples)
        {
            Sample sample("");

            if (sample.Load(path, name))
            {
                outSamples.push_back(sample);
            }
        }
    };

    m_samples.clear();

    //{
    //    Sample sample("terrain");
    //    sample.m_terrainTest = true;
    //    m_samples.push_back(sample);
    //}

#ifdef ANDROID
    // it works, but is about 1 second per frame ;P
#else
    //{
    //    Sample sample("world");
    //    sample.m_worldTest = true;
    //    m_samples.push_back(sample);
    //}
#endif

    RecursiveWalker::Visit("", m_samples);

#ifdef USE_ASSIMP
    //{
    //    Sample sample("duck", "models/duck.dae", 0.25f, ResourceParams::LoadFlags_NoLights);
    //    sample.m_rot = glm::vec3(-2.86f, 0, 0.38f);
    //    //sample.m_zoom = 1.56f; << looks better without it
    //    sample.m_ambient = 0.01f;
    //    m_samples.push_back(sample);
    //}

    #if 0 // empty: fix me
    m_samples.push_back(Sample("teapots", "models/teapots.dae"));
    m_samples.push_back(Sample("hierarchy", "models/hierarchy.lwo"));
    #endif

    #ifdef ANDROID
    // skip until animation works
    #else
    // TODO: platform filter
    //{
    //    Sample sample("bob (animated mesh)", "models/bob.md5mesh", 1.0f, ResourceParams::LoadFlags_NoLights);
    //    sample.m_zoom = 50.0f;  // << fudge: calculated bounding is wrong
    //    m_samples.push_back(sample);
    //}
    #endif

    //{
    //    Sample sample("ladybug", "models/ladybug/a/ladybug.fbx", 1.0f / 35.0f);
    //    sample.m_rot = glm::vec3(-76.7601624f, 0, 6.80737782f);
    //    // beware: adjusting the scale exposes bug in debug rendering lights
    //    sample.m_sceneHasLights = true;
    //    m_samples.push_back(sample);
    //}

    //m_samples.push_back(Sample("teapots instanced", "models/teapot_instancenodes.dae"));
    //m_samples.push_back(Sample("Cableender", "models/Kabelende/Cableender.fbx", 1.0f / 300.0f));

    //m_samples.push_back(Sample("karen suit", "models/karen/Karen_Suit.dae", 15.0f));
    //m_samples.push_back(Sample("cube: normals", "models/cube/normal/cube.fbx", 0.5f)); // give a little border
    //m_samples.push_back(Sample("cube: specular", "models/cube/spec/cube.fbx", 0.5f)); // give a little border

    #if 0 // crashes: iirc this was my srgb john hable lighting test?
    {
        Sample sample("document1", "models/FX Composer/Project2/Document1.dae", 1.0f);
        sample.m_sceneHasLights = true;

        //CameraInput::SetRot(glm::vec3(2.16f, 0, 0.17f));
        //CameraInput::SetZoom(4.56f);
        //sceneHasLights = true;

        m_samples.push_back(sample);
    }
    #endif

    #if 0 // empty: fix me
    {
        Sample sample("alex", "models/alex/Alex.FBX", 1.0f / 60.0f);
        //CameraInput::SetRot(glm::vec3((float)-M_PI, 0, 0));
        //ambient = 0.3f;
    }
    #endif

    //m_samples.push_back(Sample("monkey", "models/monkey/monkey.obj", 1.0f / 200.0f));
    //m_samples.push_back(Sample("lara croft", "models/Lara_Croft/Lara_Croft.obj", 0.25f)); // possible bounding error, not framed without this, but it's a more sensible scale anyway

    #if 0 // weird transparency issue
    m_samples.push_back(Sample("olga", "models/Olga Segova/olga.obj", 0.25f)); // weirdly off centre. is probably breaking radius code
    #endif

    //{
    //    Sample sample("sponza", "models/sponza/sponza.obj", 0.01f);
    //
    //    //CameraInput::SetPos(glm::vec3(/*8.66f, 2.85f, 0.49f*/0, 0, 0));
    //    sample.m_rot = glm::vec3((float)-M_PI, 0, 0);
    //    sample.m_ambient = 0.3f;
    //
    //    sample.m_orbitCamera = false;
    //    m_samples.push_back(sample);
    //}
#endif

    //{
    //    Sample sample("acc: shao jun", "models/acc/PC_ShaoJun.psk", 1.0f / 100.0f);
    //    sample.m_rot = glm::vec3((float)-M_PI, 0, 0);
    //    //if (strstr(name, "PC_ShaoJun")) ambient = 0.3f;
    //    m_samples.push_back(sample);
    //
    //    // retain most of above settings
    //    sample.m_description = "acc: orelov";
    //    sample.m_filenames.clear();
    //    sample.AddFile("models/acc/PC_Orelov.psk");
    //    m_samples.push_back(sample);
    //}

    //{
    //    Sample sample("triss");
    //    sample.AddFile("models/witcher3/triss1_w2mesh/body_01_wa__triss.w2mesh");
    //
    //    // load some skin too
    //    // 1/4 = ?
    //    // 2 = bloody hands
    //    //m_scene->Import("models/witcher3/triss1_w2mesh/t_04_wa__body_triss.w2mesh", params);
    //
    //    sample.AddFile("models/witcher3/triss1_w2mesh/body_01_wa__triss_sleeve.w2mesh");// sleeves
    //    sample.AddFile("models/witcher3/triss1_w2mesh/h_01_wa__triss.w2mesh");          // head
    //    sample.AddFile("models/witcher3/triss1_w2mesh/c_01_wa__triss.w2mesh");          // hair
    //    sample.AddFile("models/witcher3/triss1_w2mesh/he_01_wa__triss.w2mesh");         // eyes, mouth etc
    //    sample.AddFile("models/witcher3/triss1_w2mesh/t_02_wa__body_triss.w2mesh");     // chest and hands
    //    sample.AddFile("models/witcher3/triss1_w2mesh/necklace_01_wa__triss.w2mesh");   // necklace
    //    sample.m_scale = 0.5f;
    //    m_samples.push_back(sample);
    //}

    for (const Sample& sample : m_samples)
        samples.push_back(sample.m_description);

    if (m_chosenSample < 0 || m_chosenSample >= m_samples.size())
        m_chosenSample = 0;
    defaultSample = m_chosenSample;

    #ifdef DEFAULT_SAMPLE
    for (int i = 0; i < m_samples.size(); ++i)
        if (!strcmp(m_samples[i].m_description, DEFAULT_SAMPLE))
            defaultSample = i;
    #endif
}

void RenderApplication::SetArguments(const std::vector<std::string>& arguments)
{
    m_chosenSample = -1;

    for (ApplicationOption& option : m_applicationOptions)
        option.m_state = false;

    for (int i = 0; i < arguments.size(); )
    {
        const std::string& arg = arguments[i++];
        const char* argcstr = arg.c_str();
        if (!strncmp(argcstr, "--", 2))
        {
            argcstr += 2;

            if (!strcmp(argcstr, "sample"))
            {
                if (i < arguments.size())
                {
                    const std::string& param = arguments[i++];
                    m_chosenSample = atoi(param.c_str());
                }
            }
            else
            {
                for (ApplicationOption& option : m_applicationOptions)
                    if (!strcmp(argcstr, option.m_arg))
                        option.m_state = true;
            }
        }
    }

    SaveOptions();
}

bool RenderApplication::Init(const ApplicationInitData& initData, const size_t initDataSize)
{
    m_initData = new byte[initDataSize];
    memcpy(m_initData, &initData, initDataSize);

    Input::Init(initData);
    FileSystem::Init();
    RenderDoc::Init();

    InitScene(initData);

    FrameStatsHelper::Get().Init();

    return true;
}

void RenderApplication::InitScene(const ApplicationInitData& initData)
{
    assert((uint)m_chosenSample < (uint)m_samples.size());
    const Sample& sample = m_samples[m_chosenSample];
    const bool altDuckSetup = m_options.m_shadows && 1;

    LightingConfig lightingConfig;
    #ifdef GLOBAL_POS_LIGHT
    lightingConfig.AddPointLight();
    #else
    lightingConfig.AddDirLight();
    #endif

    #ifdef TWEAK_ENABLED
    m_tweakWindow = new TweakWindow(initData);
    #endif
    //redo:
    m_device = new Device(initData, lightingConfig, &m_resourcesWrapper); // additional scope block to ensure device is destructed last
    if (m_options.m_halfRes)
        m_device->SetDownscale(2);

    {
        bool deviceSupportsClipDistance = m_device->SupportsClipDistance();

        m_camera = new Camera;
        UpdateCameraAspectRatio();

        //
        m_mainView = new View;
        //#ifdef TERRAIN_TEST
        //m_mainView->SetViewName("MainView");
        //#endif

        m_graph = new Graph(ResourceName("main"), UseGBufferOnlyHalfRes());
        m_device->RegisterAttachable(m_graph);

#ifdef USE_STUB_PASS
        m_graph->Setup_AddNode(new StubPass);
        m_graph->Setup_AddNode(m_debugGraphNode = new DebugGraphNode);
        m_device->RegisterInitable(m_debugGraphNode);

        m_device->Attach();
#else
        ShadowCallback* shadowCallback = nullptr;
        const char* shadowDepthName = nullptr;

        if (m_options.m_shadows)
        {
            shadowDepthName = "mainShadowDepth";
            m_shadowCasterSceneGraphNode = new ShadowCasterSceneGraphNode(
                "mainShadow",
                GraphBuilder2::Scene::Shadow,
                DeviceRenderTargetFormat_ARGB_Float,    // TODO: should be 'none'
                1,                                      // TODO: no downscale support?
                shadowDepthName,
                0);
            m_graph->Setup_AddNode(m_shadowCasterSceneGraphNode);

            ShadowConstants& shadowConstants = m_shadowCasterSceneGraphNode->GetShadowConstants();
            if (sample.m_terrainTest)
            {
                bool dynamicFrustum = true; // true = attempt to calculate clip rect, rather than using a hardcoded one
                m_shadowCasterSceneGraphNode->InitShadowParams(false, dynamicFrustum);
                shadowConstants.m_cpp.distanceOverride = 20.0f;
            }
            else
            {
                // no point setting any cascade distances if we pass dynamicFrustum==false, aka useFixedOrthoBounds), see comment by check
                m_shadowCasterSceneGraphNode->InitShadowParams(true, false);
            }

            shadowCallback = &(m_shadowCasterSceneGraphNode->GetShadowCallback());
        }
        else
            m_shadowCasterSceneGraphNode = nullptr;

        int allPassSceneRendererFlags = 0;

        if (sample.m_terrainTest)
        {
            #ifdef TERRAIN_TEST_CLEAR_BACKGROUND
            #else
            allPassSceneRendererFlags |= SceneRendererFlags_HasSkyBox; // HasSkyBox() checks elsewhere will mean this can use LoadOp_DontCare, not LoadOp_Clear (but will look bad in wireframe)
            #endif

            if (deviceSupportsClipDistance)
            {
                const int reflectionDownsample = 1;//2;
                m_reflectionSceneGraphNode = new ForwardSceneRendererPass("reflectionScene", GraphBuilder2::Scene::Reflection, DeviceRenderTargetFormat_ARGB_U8, reflectionDownsample, "reflectionDepth", shadowCallback, allPassSceneRendererFlags);
                m_graph->Setup_AddNode(m_reflectionSceneGraphNode);
            }
            else
                m_reflectionSceneGraphNode = nullptr;
        }

        const int mainPassSceneRendererFlags = allPassSceneRendererFlags | SceneRendererFlags_RunInitables;
        if (m_options.m_deferred)
        {
            VelocityFormat velocityFormat = VelocityFormat_None;
            int downscale = UseGBufferOnlyHalfRes() ? 2 : 1;

            #ifdef USE_TAA
            if (m_options.m_postProc)
                velocityFormat = TAAGraphNode::VelocityU8 ? VelocityFormat_U8 : VelocityFormat_U16;
            #endif

            const DeferredLightingType lightingType = m_options.m_tiledLighting ? DeferredLightingType_Tiled : DeferredLightingType_Stencil;
            m_mainSceneGraphNode = new DeferredSceneGraphNode("mainScene", GraphBuilder2::Scene::Main, DeviceRenderTargetFormat_ARGB_Float, downscale, SceneGraphNode::DefaultDepthTarget, shadowCallback, mainPassSceneRendererFlags, lightingType, velocityFormat);
        }
        else
        {
            m_mainSceneGraphNode = new ForwardSceneRendererPass("mainScene", GraphBuilder2::Scene::Main, DeviceRenderTargetFormat_ARGB_Float, 1, SceneGraphNode::DefaultDepthTarget, shadowCallback, mainPassSceneRendererFlags);
        }
        m_graph->Setup_AddNode(m_mainSceneGraphNode);

        GodRaysGraphNode* godRaysPass = nullptr;
        WaterGraphNode* waterPass = nullptr;
        if (sample.m_terrainTest && m_options.m_terrainWater)
        {
            waterPass = new WaterGraphNode(m_device, sample.m_config, deviceSupportsClipDistance, UseGBufferOnlyHalfRes());
            m_graph->Setup_AddNode(waterPass);
        }

        m_debugGraphNode = new DebugGraphNode;
        m_device->RegisterInitable(m_debugGraphNode);

        if (m_options.m_shadows)
            m_shadowCasterSceneGraphNode->SetDebugQueue(m_debugGraphNode->GetDebugQueue());

        if (m_options.m_postProc)
        {
            m_graph->Setup_AddNode(new ToneMapGraphNode);

            if (m_options.m_deferred)
            {
                m_graph->Setup_AddNode(new ToonShaderGraphNode(m_device)); // needs diffuse and lighting output textures

                #ifdef USE_INTEL_SSAO
                bool enableIntelSSAO = true;
                #else
                bool enableIntelSSAO = false;
                #endif
                
                bool enableLegacySSAO = !enableIntelSSAO;
                #ifdef USE_LEGACY_SSAO
                #else
                enableLegacySSAO = false;
                #endif

                m_graph->Setup_AddNode(new ASSAOGraphNode(enableIntelSSAO));             // currently, this does need normals, but ultimately it won't
                m_graph->Setup_AddNode(new SSAOGraphNode(m_device, enableLegacySSAO));   // needs normals
            }

            m_graph->Setup_AddNode(new BloomGraphNode);

            if (sample.m_terrainTest)
            {
                godRaysPass = new GodRaysGraphNode;
                m_graph->Setup_AddNode(godRaysPass);
            }

            m_graph->Setup_AddNode(new ChromaticShiftGraphNode);

            if (m_options.m_deferred) // velocity and normals only available in deferred
            {
                #ifdef USE_TAA
                m_graph->Setup_AddNode(new TAAGraphNode(m_mainView));
                #else
                m_graph->Setup_AddNode(new AntiAliasGraphNode);
                #endif
            }
        }

        m_graph->Setup_AddNode(m_debugGraphNode);
        m_graph->Setup_AddNode(new CopyGraphNode); // TODO: can we remove this?

        {
            Timer timer;
            Log("Attach()\n");
            m_device->Attach();
            Log("done in %.02f seconds\n", timer.Update());
        }

        m_TweakVars = new DemoTweakClass;

        if (m_options.m_culling)
            m_scene = new Scene(new FrustumCulledSceneRenderer());
        else
            m_scene = new Scene(new ImmediateSceneRenderer());

        bool sceneHasLights = false; // TODO: improve on this

    #ifdef TWEAK_ENABLED
    //TweakSystem::Get().Dump();
    #endif

        CameraInput::Init();
        m_cameraInputViewportCallback = CameraInput::CreateInitable();
        m_device->RegisterInitable(m_cameraInputViewportCallback);

        if (m_options.m_shadows && !sample.m_worldTest) // worldTest is slow enough as it is without adding more passes
        {
            ResourceParams params;
            params.SetFlags(ResourceParams::LoadFlags_NoLights); // lights are possibly ok, but we want to stick with the ones from SetDeferredLightsOnViewLighting()
            //SceneObject* obj = m_scene->Import("models/cube/normal/cube.fbx", params);
            SceneObject* obj = m_scene->Import("base/cube.dae", params);

            glm::vec3 pos;
            float scaleMul = 1.0f;
            if (sample.m_terrainTest)
            {
                pos = glm::vec3(0, 1, 0);
                scaleMul = 0.1f;
            }
            else if (altDuckSetup)
                pos = glm::vec3(0, 0, 10);
            else
                pos = glm::vec3(0, 0, -10);
            scaleMul *= 100.0f;

            glm::matrix scale = glm::scale(glm::vec3(0.1f * scaleMul));
            glm::matrix matrix = glm::mul(scale, glm::translate(pos));
            obj->SetLocalMatrix(matrix);

            //m_scene->AddObject(obj); // TODO: this crashes on shutdown as it's already imported. scene should check for an object being added multiply as this is confusing
        }

    #if defined(SKINANDBONES_REF_TEST)
        SceneObject* obj = scene.Import("models/box.ms3d"); g_cameraZoom = 20.0f;
    #else
        bool orbitCamera = false;
        if (sample.m_terrainTest)
        {
            LandscapeSceneObject::Setup setup;
            setup.device = m_device;
            setup.config = &sample.m_config;
            setup.waterPass = waterPass;
            setup.godRaysPass = godRaysPass;

            #if 1
            m_landscapeSceneObject = SceneObject::Create<LandscapeSceneObject>(setup, m_scene->GetRoot());
            #elif 0 // debug texture to compare normals output vs a reference cube
            m_landscapeSceneObject = new LandscapeSceneObject(m_device, "flat.png", "seamask-blur-reduced.tga", waterPass, godRaysPass);
            #elif 1
            m_landscapeSceneObject = new LandscapeSceneObject(m_device, "0011-emergent-landscapes-blur-reduced.jpg", "seamask-blur-reduced.tga", waterPass, godRaysPass);
            #else
            m_landscapeSceneObject = new LandscapeSceneObject(m_device, "heightmaps/Rocky Land and Rivers/HeightMap.jpg", "seamask-blur-reduced.tga", waterPass, godRaysPass);
            #endif

            if (deviceSupportsClipDistance)
                m_reflectionView = new ReflectionView(m_device, lightingConfig);
            else
                m_reflectionView = nullptr;

            m_cullables = new PlaceholderCullableObjects(*m_scene, sample.m_config);
        }
        else if (sample.m_worldTest)
        {
            World::Setup setup;
            setup.device = m_device;
            setup.config = &sample.m_config;

            m_world = SceneObject::Create<World>(setup, m_scene->GetRoot());

            m_sceneCentre = glm::vec3(0);
            m_sceneRadius = 10.0f;

            CameraInput::SetOrbitCamera(false);
            CameraInput::SetPos(glm::vec3(0, 2, -20));
        }
        
        if (sample.m_meshes.size())
        {
            ambient = 0.2f;

            // import scene for chosen sample
            ResourceParams rootParams;
            rootParams.SetFlags(sample.m_loadFlags);
            rootParams.SetScale(sample.m_scale);
            rootParams.SetConfigFile(&sample.m_config);
            for (const Sample::Mesh& mesh : sample.m_meshes)
            {
                ResourceParams params(rootParams);

                bool cullFade = (mesh.m_cull && mesh.m_fade);
                if (cullFade)
                {
                    params.SetFlags(ResourceParams::LoadFlags_ForceTransparent | ResourceParams::LoadFlags_ForceBackfaceCulling);
                    params.AddPixelShaderDefine(ShaderDefine("OBJECT_FADE", ""));
                }

                SceneObject* obj = m_scene->Import(mesh.m_filename.c_str(), params);

                glm::matrix matrix = obj->GetLocalMatrix();
                obj->SetLocalMatrix(glm::mul(mesh.m_matrix, matrix));

                if (cullFade)
                    obj->SetCullAndFadeDistances(mesh.m_cull, mesh.m_fade);

                if (mesh.m_anim.size())
                {
                    if (MeshSceneObject* meshSceneObject = (MeshSceneObject*)obj->GetFirstChildOfType(MeshSceneObject::Type))
                    {
                        size_t numAdded = 0;
                        for (const std::string& anim : mesh.m_anim)
                        {
                            // import resource, but don't add it to the scene
                            Resource* resource = Resources::Load(anim.c_str(), rootParams);
                            obj->AddRefResource(resource);

                            // copy animations
                            SceneObject* animResourceRoot = Resources::GetRootAndAddRef(resource);
                            if (MeshSceneObject* animSceneObject = (MeshSceneObject*)animResourceRoot->GetFirstChildOfType(MeshSceneObject::Type))
                            {
                                meshSceneObject->ImportAnimations(animSceneObject);
                                numAdded++;
                            }

                            Resources::Free(resource); // free the reference we took, as we've now stored it in obj
                        }

                        if (numAdded)
                            meshSceneObject->SetAnimation(0);
                    }
                }
            }

            sceneHasLights = sample.m_sceneHasLights;
            ambient = sample.m_ambient;

            CameraInput::SetZoom(sample.m_zoom);
            CameraInput::SetPos(glm::vec3(0, 0, 0));
            CameraInput::SetRot(altDuckSetup ? glm::vec3(0, 0, 0) : sample.m_rot);

            orbitCamera = sample.m_orbitCamera && !altDuckSetup;
            CameraInput::SetOrbitCamera(orbitCamera);
        }
    #endif

        m_defaultGlobalLights = new DefaultGlobalLights(ambient);
        if (!sceneHasLights)
            m_defaultGlobalLights->AddTweakables();

        if (sample.m_terrainTest || sample.m_worldTest) // && defined(USE_SHADOWS)
        {
            m_defaultGlobalLights->SetGlobalLightVector(glm::vec3(0, -0.097, -0.161f));
            m_defaultGlobalLights->SetGlobalLightWorldSpace(true);
            m_defaultGlobalLights->HideDebugName();
        }

        Bounds sceneBounds = m_scene->CalcBounds();

        if (sceneBounds.IsInitialised())
        {
            m_sceneCentre = sceneBounds.CalcCentre();
            m_sceneRadius = sceneBounds.CalcRadius();
        }
        else
        {
            m_sceneCentre = glm::vec3(0);
            m_sceneRadius = 10.0f;
        }

        if (!sample.m_terrainTest)
        {
            glm::matrix matrix = glm::translate(m_sceneCentre);
            SkySphere::Setup setup;
            setup.name = "SkyBox";
            setup.matrix = &matrix;
            setup.device = m_device;
            //setup.parent = m_scene->GetRoot();

            SkySphere* skySphere = SceneObject::Create<SkySphere>(setup, m_scene->GetRoot());//new SkySphere(m_device);
            skySphere->SetPos(m_sceneCentre);
            skySphere->SetNullBounds(); // don't contribute to scene bounds
            //m_scene->AddObject(skySphere);
        }

        if (!sample.m_terrainTest && !sample.m_worldTest)
        {
            if (orbitCamera) // otherwise we just muck up the position we set
                CameraInput::InitForScene(m_sceneCentre, m_sceneRadius);
        }

        if (sample.m_terrainTest)
        {
            #ifdef TERRAIN_TEST_GOD_RAYS
            CameraInput::SetPos(glm::vec3(/*2.01f, 0.37f, 0.88f*/-5.65f, 0.38f, 1.67f));
            #else
            CameraInput::SetPos(glm::vec3(0, 1.0f, 0));
            #endif

            #ifdef TERRAIN_TEST_GOD_RAYS
                CameraInput::SetRot(glm::vec3(/*0.78f, 0.0f, 0.02f*/7.55f, 0.0f, 0.12f));
                CameraInput::SetZoom(15.5f);
                CameraInput::NextCamera();
            #else
                #ifdef TERRAIN_TEST_WATER_EDGE
                CameraInput::SetOrbitCamera(false);
                CameraInput::SetPos(glm::vec3(-9.48f, 0.57f, -0.29f));
                CameraInput::SetRot(glm::vec3(-4.73f, 0, 0.09f));
                #elif 1
                CameraInput::SetOrbitCamera(false);
                CameraInput::SetPos(glm::vec3(0, 4.5f, 9.0f));
                CameraInput::SetRot(glm::vec3(3.14, 0, 0.45));
                #else
                CameraInput::SetRot(glm::vec3(0.06f, 0, 0.67f));
                CameraInput::SetZoom(15.5f);
                #endif
            #endif

            CameraInput::SetupForTerrain();
        }
#endif // USE_STUB_PASS
    }

#ifdef ANDROID
    if (m_options.m_windowed && m_debugGraphNode)
    {
        const AndroidApplicationInitData& androidInitData = (const AndroidApplicationInitData&)initData;
        m_debugGraphNode->SetBorders(androidInitData.m_borderTop, androidInitData.m_borderBot);
    }
#endif
}

void RenderApplication::UpdateCameraAspectRatio()
{
    Camera::PerspectiveVars cameraPerspectiveVars;
    cameraPerspectiveVars.m_zNear = 0.01f;
    cameraPerspectiveVars.m_zFar = 1000.0f;
    cameraPerspectiveVars.m_aspect = m_device->GetAspect();
    m_camera->SetPerspectiveVars(cameraPerspectiveVars);
}

void RenderApplication::PreTick()
{
    Input::PreMessageLoopUpdate();
}

bool RenderApplication::Tick(const ApplicationTickData& tickData)
{
    const Sample& sample = m_samples[m_chosenSample];
    FrameStatsHelper& frameStatsHelper = FrameStatsHelper::Get();
    FrameStats lastFrameStats;
    float dt = frameStatsHelper.BeginTick(lastFrameStats);
    Timer tickTicker;

    uint oldWidth = m_device->GetWidth(), oldHeight = m_device->GetHeight(); // nb. these are *scaled* dimensions

#ifdef USE_STUB_PASS
    m_device->BeginFrame();
    m_device->BeginView(true); // TODO: i just hacked a 'true' in here to get it to build, come back to this when this is worth testing
#else
    Input::Update(dt);

    m_debugGraphNode->FrameReset();
    if (DebugQueue* debugQueue = m_debugGraphNode->GetDebugQueue())
    {
        if (m_TweakVars->m_renderSceneRadius)
            debugQueue->AddSphere(m_sceneCentre, m_sceneRadius);

        if (m_TweakVars->m_renderUnitSphere)
            debugQueue->AddSphere(glm::vec3(0), 1.0f);
    }

    CameraInput::Update(m_device, m_camera, dt);

    if (sample.m_terrainTest)
    {
        // during scene update, we'll call LandscapeSceneObject::Update()
        // (confusingly?) this will call WaterGraphNode::LandscapeUpdate()
        // which uses ReflectionView::Water_GetVars() to read g_ReflectionView->m_camera().
        // so we need to update ReflectionView's camera before Scene::Update()
        if (m_reflectionView)
            m_reflectionView->UpdateCameraFrom(m_camera);
    }

    if (m_options.m_extraDeferredLights && !m_options.m_shadows)
        ;
    else
        m_TweakVars->m_debugDeferredLights = false;

    // setup a default set of lights
    // these will then be overriden by Scene::Update() if any SceneObjectLights are in the Scene
    ViewLighting viewLighting;
    m_defaultGlobalLights->SetOnViewLighting(viewLighting);
    if (m_options.m_deferred && m_TweakVars->m_debugDeferredLights)
        SetDeferredLightsOnViewLighting(viewLighting, m_sceneCentre, m_sceneRadius, dt);

    m_scene->Update(dt);

    if (sample.m_terrainTest)
    {
        m_cullables->Update();
        m_landscapeSceneObject->Update(dt, m_defaultGlobalLights->GetGlobalLight().m_vector); // TODO: this shouldn't exist!
    }

    #ifdef SKINANDBONES_REF_TEST
    DirectX::XMMATRIX objRot = DirectX::XMMatrixRotationRollPitchYaw(0.5f, 0, 0.5f);
    obj->SetLocalMatrix(objRot);
    #endif

    #ifdef TWEAK_ENABLED
    TweakSystem::Get().Poll();
    #endif

    glm::vec2 resolution((float)oldWidth, (float)oldHeight);
    resolution /= UseGBufferOnlyHalfRes() ? 2.0f : 1.0f;
    m_dtSmoother.Update(dt);
    dt = m_dtSmoother.Get();
    m_debugGraphNode->SetStats(lastFrameStats, resolution); // render stats

    PassTimingVector timings;
    m_device->PopulatePassTimings(timings); // on vulkan this information is actually updated after BeginFrame(), but a little latency seems ok
    m_debugGraphNode->SetPassTimings(timings);

    m_device->BeginFrame();

    m_scene->ApplySceneLightsToViewLighting(m_device->GetLightingConfig(), viewLighting);

    if (sample.m_terrainTest && m_reflectionSceneGraphNode)
        m_reflectionSceneGraphNode->Configure(m_reflectionView, m_camera, m_scene, viewLighting);

    if (m_options.m_shadows)
    {
        Camera fixedApectRatioCamera(*m_camera);
        Camera::PerspectiveVars persp;
        persp.m_aspect = m_shadowCasterSceneGraphNode->GetAspectRatio();
        persp.m_fovy = m_camera->GetFOV();
        persp.m_zNear = m_camera->GetZNear();
        persp.m_zFar = m_camera->GetZFar();
        fixedApectRatioCamera.SetPerspectiveVars(persp);

        bool hitPlane = false;
        glm::vec3 hitPos;

        if (sample.m_terrainTest)
        {
            float maxDist = m_landscapeSceneObject->CalculateCameraFarClip(fixedApectRatioCamera, hitPos);

            if (persp.m_aspect == 1.0f)
                maxDist += 10.0f; // TODO: fixme, manual fudge after forcing aspect ratio

            if (maxDist)
            {
                //Log("hit at dist %.02f\n", maxDist);
                m_shadowCasterSceneGraphNode->OverrideZFar(maxDist);
                hitPlane = true;
            }
        }

        if (!hitPlane)
        {
            // TODO: set hit pos to be some arbitrary far distance from the camera (eg. far clip) along the camera ray
            //m_shadowCasterSceneGraphNode->SetHitPos(hitPos);
        }

        const Light& globalLight = m_defaultGlobalLights->GetGlobalLight();
        m_shadowCasterSceneGraphNode->SetupForCascades(&fixedApectRatioCamera, globalLight, hitPlane ? &hitPos : nullptr);
        m_shadowCasterSceneGraphNode->Configure(m_mainView, &fixedApectRatioCamera, m_scene, viewLighting); // we'll call Configure() again internally to change the camera, but everything else remains
    }

    m_mainSceneGraphNode->Configure(m_mainView, m_camera, m_scene, viewLighting);
#endif // USE_STUB_PASS

    if (sample.m_worldTest)
        m_world->PreRender(m_device, m_camera);

    // we need a Pass, but if we wrap the pass inside the View
    // - you're forced to use Views, which wasn't the design i wanted
    // - you can't add you own debug rendering
    m_graph->Begin(m_device);
    {
        //mainView.Render(&device, &camera, scene, viewLighting);

        // debug rendering moved to DebugPostProcess
    }
    m_graph->PostProcessAndEnd(m_device);

	// present
    {
        Timer presentTimer;
        m_device->Present(false); // TODO: can we remove this flag?
        frameStatsHelper.SetPresentTime(presentTimer.Update());
    }

    //if (sample.m_terrainTest)
    //    device.PopDebugEvent();

#ifdef USE_STUB_PASS
#else
    // i think this is really just a redundant debug now
    if (Input::Held('R') || m_TweakVars->m_needsReload)
    {
        m_TweakVars->m_needsReload = false;

        DoneScene();
        InitScene(*((ApplicationInitData*)m_initData));
    }

    m_camera->EndFrame();

    Input::EndFrame();
#endif

    frameStatsHelper.EndTick(tickTicker.Update());

    // primarily this is for android, but can't hurt
    if (m_device->GetWidth() != oldWidth || m_device->GetHeight() != oldHeight)
    {
        // Vulkan::RecreateSwapChain() has been called
        // SwapChain has optionally overridden createInfo.preTransform
        // Vulkan::Attach() has been called, updating the Device width/height
        // we also need to manually do the following
        UpdateCameraAspectRatio();
        DebugText::RecalculateFontSize(m_device);
    }

    return true;
}


void RenderApplication::DoneScene()
{
    m_device->Detach();
    m_device->UnregisterInitable(m_cameraInputViewportCallback);
    m_device->UnregisterInitable(m_debugGraphNode);

#ifdef USE_STUB_PASS
    delete m_graph;
    delete m_device;
#else
    delete m_defaultGlobalLights;
    delete m_cameraInputViewportCallback;
    delete m_scene;
    delete m_TweakVars;
    delete m_graph;
    delete m_camera;
    delete m_device;
#ifdef TWEAK_ENABLED
    delete m_tweakWindow;
#endif
#endif
}


void RenderApplication::Done()
{
    DoneScene();
    Input::Done();
}


void RenderApplication::SetDeferredLightsOnViewLighting(ViewLighting& viewLighting, const glm::vec3& sceneCentre, float sceneRadius, const float dt)
{
    static float time = 0;

#if 1
    const size_t numDeferredLights = 64;
    //const size_t numDeferredLights = 2;
    const float ringRadius = sceneRadius * 0.25f;//0.16f;//20.0f;
    const float ringYFreqMul = 4.0f;
    const float ringYMagMul = ringRadius * 0.5f;//10.0f;

    Light deferredLights[numDeferredLights];

    const float twoPi = (float)M_PI * 2.0f;
    const float step = twoPi / (float)numDeferredLights;
    Light* light = &deferredLights[0];
    float f = 0;
    for (unsigned int i = 0; i < numDeferredLights; ++i, f += step, ++light)
    {
        glm::vec3 vec = glm::vec3(0, 0, ringRadius);
        glm::matrix matrix = glm::rotate(f + time, glm::vec3(0, 1, 0));
        vec = glm::transform(vec, matrix);
        vec += sceneCentre;
        vec += glm::vec3(0, sinf(f * ringYFreqMul) * ringYMagMul, 0);

        DebugLocator::Queue(glm::translate(vec));

        float l = 1.0f;
        light->m_vector = vec;
        light->m_debugRenderflags = Light::DebugRenderFlags_Locator | Light::DebugRenderFlags_Radius;
        light->m_isPoint = /*(i % 2) == 0;*/true;
        light->m_radius = ringYMagMul;// 10.0f;
        light->m_colour = glm::vec3(l, l, l);
        light->SetName("orbit");

        //Sphere::Queue(light->m_vector, light->m_radius, true); << outside View, won't work << nb. lights can be rendered by gDebugLightOptions.RenderMarkers
    }
#else
    const size_t numDeferredLights = 1;
    Light deferredLights[numDeferredLights];
    DirectX::XMVECTOR pos = DirectX::XMVectorAdd(sceneCentre, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, 10)));
    //Sphere::Queue(pos, 10.0f, true);
    deferredLights[0].m_isPoint = true;
    deferredLights[0].m_radius = 10.0f;
    deferredLights[0].m_colour = DirectX::XMFLOAT3(1, 1, 1);
    DirectX::XMStoreFloat3(&deferredLights[0].m_vector, pos);
#endif

    viewLighting.SetDeferredLights(deferredLights, numDeferredLights);

    time += dt;
}


bool RenderApplication::UseGBufferOnlyHalfRes() const
{
#ifdef DEVICE_USE_DOWNSCALE
    return false;
#else
    return m_options.m_deferred && m_options.m_halfRes;
#endif
}
