// concrete Application class for demo

#include "stdafx.h"

//#define GLOBAL_POS_LIGHT // this define has to go before we include DefaultGlobalLights.h

#include "DemoApplication/DemoApplication.h"
#include "DemoApplication/SkySphere.h"
#include "DemoApplication/StubPass.h"
#include "DemoApplication/UnitCube.h"
#include "contrib/glm/gtx/intersect.hpp" // or glm/ext.hpp

float ambient = 0.2f; // note: overridden by Sample

#define USE_DEFERRED_RENDERER
#define ENABLE_SCENE_OBJECT_CULLING // TODO: strange spike when we go to zero objects. SetObjectRenderData() in SubPass was added to fix crash. relevant?
//#define USE_STUB_PASS // nb. need to comment CameraView::DebugRender() out of DebugPass
//#define SKINANDBONES_REF_TEST
#define TERRAIN_TEST
//#define TERRAIN_TEST_GOD_RAYS
//#define TERRAIN_TEST_WATER_EDGE
//#define DEBUG_RENDER_UNIT_CUBE

#define USE_INTEL_SSAO
#ifndef USE_INTEL_SSAO
    //#define USE_LEGACY_SSAO
#endif

#define USE_TAA
#define USE_POSTPROCESS
#define USE_SHADOWS
#define ALT_DUCK_SETUP

#if defined(USE_SHADOWS) || defined(ALT_DUCK_SETUP)
#else
    #define ALLOW_DEFERRED_LIGHTS
#endif

Application* gApplication = new RenderApplication;

RenderApplication::RenderApplication() 
    : Application()
{
#ifdef ANDROID
    m_options.m_deferred = false; // off by default for now
    m_options.m_tiledLighting = false;
    m_options.m_postProc = false; // needs debugging ;P
    m_options.m_halfRes = true;
#endif

    m_applicationOptions.push_back(ApplicationOption("--culling", "Object culling", m_options.m_culling));
    m_applicationOptions.push_back(ApplicationOption("--deferred", "Deferred rendering", m_options.m_deferred));
    m_applicationOptions.push_back(ApplicationOption("--tiled_lighting", "Tiled lighting", m_options.m_tiledLighting));
    m_applicationOptions.push_back(ApplicationOption("--halfres", "Half-resolution", m_options.m_halfRes));
    m_applicationOptions.push_back(ApplicationOption("--postproc", "Post-process", m_options.m_postProc));

#if !defined(USE_DEFERRED_RENDERER)
    m_options.m_deferred = false;
#endif

#if !defined(ENABLE_SCENE_OBJECT_CULLING)
    m_options.m_culling = false;
#endif

#if !defined(USE_POSTPROCESS)
    m_options.m_postProc = false;
#endif
}

void RenderApplication::GatherSamples(std::vector<std::string>& samples)
{
    m_samples.clear();

#ifdef USE_ASSIMP
    {
        Sample sample("duck", "models/duck.dae", 0.25f, ResourceParams::LoadFlags_NoLights);
#ifdef ALT_DUCK_SETUP
#else
        sample.m_rot = glm::vec3(-2.86f, 0, 0.38f);
        //sample.m_zoom = 1.56f; << looks better without it
#endif
        sample.m_ambient = 0.01f;
        m_samples.push_back(sample);
    }

    #if 0 // empty: fix me
    m_samples.push_back(Sample("teapots", "models/teapots.dae"));
    m_samples.push_back(Sample("hierarchy", "models/hierarchy.lwo"));
    #endif

    #ifdef ANDROID
    // skip until animation works
    #else
    {
        Sample sample("bob (animated mesh)", "models/bob.md5mesh", 1.0f, ResourceParams::LoadFlags_NoLights);
        sample.m_zoom = 50.0f;  // << fudge: calculated bounding is wrong
        m_samples.push_back(sample);
    }
    #endif

    {
        Sample sample("ladybug", "models/ladybug/a/ladybug.fbx", 1.0f / 35.0f);
        sample.m_rot = glm::vec3(-76.7601624f, 0, 6.80737782f);
        // beware: adjusting the scale exposes bug in debug rendering lights
        sample.m_sceneHasLights = true;
        m_samples.push_back(sample);
    }

    m_samples.push_back(Sample("teapots instanced", "models/teapot_instancenodes.dae"));
    m_samples.push_back(Sample("Cableender", "models/Kabelende/Cableender.fbx", 1.0f / 300.0f));

    m_samples.push_back(Sample("karen suit", "models/karen/Karen_Suit.dae", 15.0f));
    m_samples.push_back(Sample("cube: normals", "models/cube/normal/cube.fbx", 0.5f)); // give a little border
    m_samples.push_back(Sample("cube: specular", "models/cube/spec/cube.fbx", 0.5f)); // give a little border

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

    m_samples.push_back(Sample("monkey", "models/monkey/monkey.obj", 1.0f / 200.0f));
    m_samples.push_back(Sample("lara croft", "models/Lara_Croft/Lara_Croft.obj", 0.25f)); // possible bounding error, not framed without this, but it's a more sensible scale anyway

    #if 0 // weird transparency issue
    m_samples.push_back(Sample("olga", "models/Olga Segova/olga.obj", 0.25f)); // weirdly off centre. is probably breaking radius code
    #endif

    {
        Sample sample("sponza", "models/sponza/sponza.obj", 0.01f);

        //CameraInput::SetPos(glm::vec3(/*8.66f, 2.85f, 0.49f*/0, 0, 0));
        sample.m_rot = glm::vec3((float)-M_PI, 0, 0);
        sample.m_ambient = 0.3f;

        sample.m_orbitCamera = false;
        m_samples.push_back(sample);
    }
#endif

    {
        Sample sample("acc: shao jun", "models/acc/PC_ShaoJun.psk", 1.0f / 100.0f);
        sample.m_rot = glm::vec3((float)-M_PI, 0, 0);
        //if (strstr(name, "PC_ShaoJun")) ambient = 0.3f;
        m_samples.push_back(sample);

        // retain most of above settings
        sample.m_description = "acc: orelov";
        sample.m_filenames.clear();
        sample.AddFile("models/acc/PC_Orelov.psk");
        m_samples.push_back(sample);
    }

    {
        Sample sample("triss");
        sample.AddFile("models/witcher3/triss1_w2mesh/body_01_wa__triss.w2mesh");

        // load some skin too
        // 1/4 = ?
        // 2 = bloody hands
        //m_scene->Import("models/witcher3/triss1_w2mesh/t_04_wa__body_triss.w2mesh", params);

        sample.AddFile("models/witcher3/triss1_w2mesh/body_01_wa__triss_sleeve.w2mesh");// sleeves
        sample.AddFile("models/witcher3/triss1_w2mesh/h_01_wa__triss.w2mesh");          // head
        sample.AddFile("models/witcher3/triss1_w2mesh/c_01_wa__triss.w2mesh");          // hair
        sample.AddFile("models/witcher3/triss1_w2mesh/he_01_wa__triss.w2mesh");         // eyes, mouth etc
        sample.AddFile("models/witcher3/triss1_w2mesh/t_02_wa__body_triss.w2mesh");     // chest and hands
        sample.AddFile("models/witcher3/triss1_w2mesh/necklace_01_wa__triss.w2mesh");   // necklace
        sample.m_scale = 0.5f;
        m_samples.push_back(sample);
    }

    for (const Sample& sample : m_samples)
        samples.push_back(sample.m_description);
}

void RenderApplication::SetArguments(const std::vector<std::string>& arguments)
{
    m_chosenSample = -1;

#ifdef _WINDOWS
    // TODO: get WindowsApplication to set these
#else
    for (ApplicationOption& option : m_applicationOptions)
        option.m_state = false;
#endif

    for (int i = 0; i < arguments.size(); )
    {
        const std::string& arg = arguments[i++];

        if (arg == "--sample")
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
                if (option.m_arg == arg)
                    option.m_state = true;
        }
    }
}

bool RenderApplication::Init(const ApplicationInitData& initData, const size_t initDataSize)
{
    m_initData = new byte[initDataSize];
    memcpy(m_initData, &initData, initDataSize);

    Input::Init(initData);
    FileSystem::Init();
    RenderDoc::Init();

    InitScene(initData);
    return true;
}

void RenderApplication::InitScene(const ApplicationInitData& initData)
{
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
    {
        m_camera = new Camera;
        UpdateCameraAspectRatio();

        //
        m_mainView = new View;
        //#ifdef TERRAIN_TEST
        //m_mainView->SetViewName("MainView");
        //#endif

        m_passChain = new PassChain(ResourceName("main"));
        m_device->RegisterAttachable(m_passChain);

#ifdef USE_STUB_PASS
        m_passChain->Setup_AddPass(new StubPass);
        m_passChain->Setup_AddPass(m_debugPass = new DebugPass);
        m_device->RegisterInitable(m_debugPass);

        m_device->Attach();
#else
    #ifdef USE_SHADOWS
        const char* shadowDepthName = "mainShadowDepth";
        m_shadowSceneRenderPass = new ShadowSceneRendererRenderPass(
            "mainShadow",
            DeviceRenderTargetFormat_ARGB_Float,    // TODO: should be 'none'
            1,                                      // TODO: no downscale support?
            shadowDepthName,
            0);
        m_passChain->Setup_AddPass(m_shadowSceneRenderPass);

        #ifdef TERRAIN_TEST
        bool dynamicFrustum = true; // true = attempt to calculate clip rect, rather than using a hardcoded one
        bool castForFarPlane = true; // true = improve the clip rect calculation, by bringing far clip in to the point it hits the landscale
        m_shadowSceneRenderPass->InitShadowParams(false, dynamicFrustum, castForFarPlane);
        #else
        m_shadowSceneRenderPass->InitShadowParams(true, false, false);
        #endif

    #else
        const char* shadowDepthName = nullptr;
    #endif

        int allPassSceneRendererFlags = 0;

    #ifdef TERRAIN_TEST
        allPassSceneRendererFlags |= SceneRendererFlags_HasSkyBox;

        const int reflectionDownsample = 1;//2;
        m_reflectionSceneRenderPass = new ForwardSceneRendererRenderPass("reflectionScene", DeviceRenderTargetFormat_ARGB_U8, reflectionDownsample, "reflectionDepth", shadowDepthName, allPassSceneRendererFlags);
        m_passChain->Setup_AddPass(m_reflectionSceneRenderPass);
    #endif

        const int mainPassSceneRendererFlags = allPassSceneRendererFlags | SceneRendererFlags_RunInitables;
        if (m_options.m_deferred)
        {
            VelocityFormat velocityFormat = VelocityFormat_None;
            int downscale = m_options.m_halfRes ? 2 : 1;

            #ifdef USE_TAA
            if (m_options.m_postProc)
                velocityFormat = TAAPass::VelocityU8 ? VelocityFormat_U8 : VelocityFormat_U16;
            #endif

            const DeferredLightingType lightingType = m_options.m_tiledLighting ? DeferredLightingType_Tiled : DeferredLightingType_Stencil;
            m_mainSceneRenderPass = new DeferredSceneRendererRenderPass("mainScene", DeviceRenderTargetFormat_ARGB_Float, downscale, Pass::SubPassSetup::AttachmentNameDepth, shadowDepthName, mainPassSceneRendererFlags, lightingType, velocityFormat);
        }
        else
        {
            m_mainSceneRenderPass = new ForwardSceneRendererRenderPass("mainScene", DeviceRenderTargetFormat_ARGB_Float, 1, Pass::SubPassSetup::AttachmentNameDepth, shadowDepthName, mainPassSceneRendererFlags);
        }
        m_passChain->Setup_AddPass(m_mainSceneRenderPass);

    #ifdef TERRAIN_TEST
        WaterPass* waterPass = new WaterPass(m_device);
        m_passChain->Setup_AddPass(waterPass);
        GodRaysPass* godRaysPass = nullptr;
    #endif

        m_debugPass = new DebugPass;
        m_device->RegisterInitable(m_debugPass);

        if (m_options.m_postProc)
        {
            m_passChain->Setup_AddPass(new ToneMapPass);

            if (m_options.m_deferred)
            {
                m_passChain->Setup_AddPass(new ToonShaderPass(m_device)); // needs diffuse and lighting output textures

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

                m_passChain->Setup_AddPass(new ASSAOPass(enableIntelSSAO));             // currently, this does need normals, but ultimately it won't
                m_passChain->Setup_AddPass(new SSAOPass(m_device, enableLegacySSAO));   // needs normals
            }

            m_passChain->Setup_AddPass(new BloomPass);

            #ifdef TERRAIN_TEST
            godRaysPass = new GodRaysPass;
            m_passChain->Setup_AddPass(godRaysPass);
            #endif

            m_passChain->Setup_AddPass(new ChromaticShiftPass);

            if (m_options.m_deferred) // velocity and normals only available in deferred
            {
                #ifdef USE_TAA
                m_passChain->Setup_AddPass(new TAAPass(m_mainView));
                #else
                m_passChain->Setup_AddPass(new AntiAliasPass);
                #endif
            }
        }

        m_passChain->Setup_AddPass(m_debugPass);
        m_passChain->Setup_AddPass(new CopyPass); // TODO: can we remove this?

        {
            Timer timer;
            Log("Attach()\n");
            m_device->Attach();
            Log("done in %.02f seconds\n", timer.Update());
        }

        m_dummy = new DummyTweakClass;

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

    #if defined(USE_SHADOWS) //&& !defined(TERRAIN_TEST)
        {
            ResourceParams params;
            params.SetFlags(ResourceParams::LoadFlags_NoLights); // lights are possibly ok, but we want to stick with the ones from SetDeferredLightsOnViewLighting()
            //SceneObject* obj = m_scene->Import("models/cube/normal/cube.fbx", params);
            SceneObject* obj = m_scene->Import("models/cube.dae", params);

            float scaleMul = 1.0f;
            #if defined(TERRAIN_TEST)
            glm::vec3 pos = glm::vec3(0, 1, 0);
            scaleMul = 0.1f;
            #elif defined(ALT_DUCK_SETUP)
            glm::vec3 pos = glm::vec3(0, 0, 10);
            #else
            glm::vec3 pos = glm::vec3(0, 0, -10);
            #endif
            glm::matrix scale = glm::scale(glm::vec3(0.1f * scaleMul));
            glm::matrix matrix = glm::mul(scale, glm::translate(pos));
            obj->SetLocalMatrix(matrix);

            //m_scene->AddObject(obj); // TODO: this crashes on shutdown as it's already imported. scene should check for an object being added multiply as this is confusing
        }
    #endif

    #if defined(SKINANDBONES_REF_TEST)
        SceneObject* obj = scene.Import("models/box.ms3d"); g_cameraZoom = 20.0f;
    #elif defined(TERRAIN_TEST)
        #if 0 // debug texture to compare normals output vs a reference cube
        m_landscapeSceneObject = new LandscapeSceneObject(m_device, "flat.png", "seamask-blur-reduced.tga", waterPass, godRaysPass);
        #else
        m_landscapeSceneObject = new LandscapeSceneObject(m_device, "0011-emergent-landscapes-blur-reduced.jpg", "seamask-blur-reduced.tga", waterPass, godRaysPass);
        #endif
        m_reflectionView = new ReflectionView(m_device, lightingConfig);

        m_scene->AddObject(m_landscapeSceneObject);

        m_cullables = new PlaceholderCullableObjects(*m_scene);
    #elif 1
        ambient = 0.2f;

        // import scene for chosen sample
        assert((uint)m_chosenSample < (uint)m_samples.size());
        const Sample& sample = m_samples[m_chosenSample];

        ResourceParams params;
        params.SetFlags(sample.m_loadFlags);
        params.SetScale(sample.m_scale);
        for (const char* filename : sample.m_filenames)
            m_scene->Import(filename, params);

        sceneHasLights = sample.m_sceneHasLights;
        ambient = sample.m_ambient;

        CameraInput::SetZoom(sample.m_zoom);
        CameraInput::SetPos(glm::vec3(0, 0, 0));
        CameraInput::SetRot(sample.m_rot);

        bool orbitCamera = sample.m_orbitCamera;
        CameraInput::SetOrbitCamera(orbitCamera);
    #else
        ambient = 0.2f;

        // - attempt to chose a reasonable default zoom for the model based on radius (but there are still issues tbh)
        // - probably move 'scale' up into the models definition, then ensure we use them when g_forceModel is set, below will do for now though.
        //   manual scale values here do help though, as they keep camera movement consistent
        // - DEBUG_RENDER_UNIT_CUBE can be used to help set a reasonable scale value and resolve offset issues
        const char* name = g_forceModel ? g_forceModel : g_models[0];
        int loadFlags = 0;
        bool orbitCamera = true;
        float scale = 1.0f;

        if (strstr(name, "duck"))
        {
            loadFlags = ResourceParams::LoadFlags_NoLights; CameraInput::SetRot(glm::vec3(-2.86f, 0, 0.38f)); CameraInput::SetZoom(1.56f); ambient = 0.01f;
        }
        else if (strstr(name, "bob.md5mesh"))
        {
            loadFlags = ResourceParams::LoadFlags_NoLights;
            CameraInput::SetZoom(50.0f); // << fudge: calculated bounding is wrong
        }
        else if (strstr(name, "ladybug"))
        {
            CameraInput::SetRot(glm::vec3(-76.7601624f, 0, 6.80737782f));
            scale = 1.0f / 35.0f;//CameraInput::SetZoom(35.0f); << beware: adjusting the scale exposes bug in debug rendering lights
            sceneHasLights = true;
        }
        else if (strstr(name, "PC_ShaoJun") || strstr(name, "PC_Orelov"))
        {
            CameraInput::SetRot(glm::vec3((float)-M_PI, 0, 0));
            scale = 1.0f / 100.0f;
            //sceneHasLights = true;
            if (strstr(name, "PC_ShaoJun"))
                ambient = 0.3f;
        }
        else if (strstr(name, "Lara_Croft"))
            scale = 0.25f; // possible bounding error, not framed without this, but it's a more sensible scale anyway
        else if (strstr(name, "monkey"))
            scale = 1.0f / 200.0f;
        else if (strstr(name, "cube"))
            scale = 0.5f; // give a little border
        else if (strstr(name, "Cableender"))
            scale = 1.0f / 300.0f;
        else if (strstr(name, "Karen_Suit"))
            scale = 15.0f;
        else if (strstr(name, "olga.obj"))
            scale = 0.25f; // weirdly off centre. is probably breaking radius code
        else if (strstr(name, "Document1.dae"))
        {
            CameraInput::SetRot(glm::vec3(2.16f, 0, 0.17f));
            CameraInput::SetZoom(4.56f);
            sceneHasLights = true;
        }
        else if (strstr(name, "Alex.FBX"))
        {
            CameraInput::SetRot(glm::vec3((float)-M_PI, 0, 0));
            scale = 1.0f / 60.0f;
            //CameraInput::SetZoom(30.0f);
            ambient = 0.3f;
        }
        else if (strstr(name, "sponza.obj"))
        {
            // TODO: set params.m_scale here, or something like that to avoid the hack in AssImpSceneLoader.cpp
            CameraInput::SetOrbitCamera(false);
            CameraInput::SetPos(glm::vec3(/*8.66f, 2.85f, 0.49f*/0, 0, 0));
            CameraInput::SetRot(glm::vec3((float)-M_PI, 0, 0));
            CameraInput::SetZoom(1.0f);
            ambient = 0.3f;
            orbitCamera = false;
            scale = 0.01f;
        }
        else if (strstr(name, "triss.w2mesh"))
            scale = 0.5f;

        ResourceParams params;
        params.SetFlags(loadFlags);
        params.SetScale(scale);
        m_scene->Import(name, params);

        if (!strcmp(name, "models/witcher3/triss1_w2mesh/body_01_wa__triss.w2mesh"))
        {
            // load some skin too
            // 1/4 = ?
            // 2 = bloody hands
            //m_scene->Import("models/witcher3/triss1_w2mesh/t_04_wa__body_triss.w2mesh", params);

            // sleeves
            m_scene->Import("models/witcher3/triss1_w2mesh/body_01_wa__triss_sleeve.w2mesh", params);

            // head
            m_scene->Import("models/witcher3/triss1_w2mesh/h_01_wa__triss.w2mesh", params);

            // hair
            m_scene->Import("models/witcher3/triss1_w2mesh/c_01_wa__triss.w2mesh", params);

            // eyes, mouth etc
            m_scene->Import("models/witcher3/triss1_w2mesh/he_01_wa__triss.w2mesh", params);

            // chest and hands
            m_scene->Import("models/witcher3/triss1_w2mesh/t_02_wa__body_triss.w2mesh", params);

            // necklace
            m_scene->Import("models/witcher3/triss1_w2mesh/necklace_01_wa__triss.w2mesh", params);
        }
    #endif

        m_defaultGlobalLights = new DefaultGlobalLights(ambient);
        if (!sceneHasLights)
            m_defaultGlobalLights->AddTweakables();

        #if defined(TERRAIN_TEST) && defined(USE_SHADOWS)
        m_defaultGlobalLights->SetGlobalLightVector(glm::vec3(0, -0.097, -0.161f));
        m_defaultGlobalLights->SetGlobalLightWorldSpace(true);
        m_defaultGlobalLights->HideDebugName();
        #endif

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

    #if !defined(TERRAIN_TEST)
        SkySphere* skySphere = new SkySphere(m_device);
        skySphere->SetPos(m_sceneCentre);
        m_scene->AddObject(skySphere);
    #endif

    #ifdef DEBUG_RENDER_UNIT_CUBE
        SceneObject* unitCube = new UnitCube();
        m_scene->AddObject(unitCube);
    #endif

    #if !defined(TERRAIN_TEST)
        if (orbitCamera) // otherwise we just muck up the position we set
            CameraInput::InitForScene(m_sceneCentre, m_sceneRadius);
    #endif

    #ifdef TERRAIN_TEST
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
    #endif
#endif // USE_STUB_PASS
    }
}

void RenderApplication::UpdateCameraAspectRatio()
{
    Camera::PerspectiveVars cameraPerspectiveVars;
    cameraPerspectiveVars.m_aspect = m_device->GetAspect();
    m_camera->SetPerspectiveVars(cameraPerspectiveVars);
}

void RenderApplication::PreTick()
{
    Input::PreMessageLoopUpdate();
}

bool RenderApplication::Tick(const ApplicationTickData& tickData)
{
    FrameStatsHelper& frameStatsHelper = FrameStatsHelper::Get();
    FrameStats lastFrameStats;
    float dt = frameStatsHelper.BeginTick(lastFrameStats);
    Timer tickTicker;

    uint oldWidth = m_device->GetWidth(), oldHeight = m_device->GetHeight();

#ifdef USE_STUB_PASS
    m_device->BeginFrame();
    m_device->BeginView();
#else
    Input::Update(dt);

    CameraInput::Update(m_device, m_camera, dt);

    #ifdef TERRAIN_TEST
    // during scene update, we'll call LandscapeSceneObject::Update()
    // (confusingly?) this will call WaterPass::LandscapeUpdate()
    // which uses ReflectionView::Water_GetVars() to read g_ReflectionView->m_camera().
    // so we need to update ReflectionView's camera before Scene::Update()
    m_reflectionView->UpdateCameraFrom(m_camera);
    #endif

    #ifdef ALLOW_DEFERRED_LIGHTS
    #else
    m_dummy->m_debugDeferredLights = false;
    #endif

    // setup a default set of lights
    // these will then be overriden by Scene::Update() if any SceneObjectLights are in the Scene
    ViewLighting viewLighting;
    m_defaultGlobalLights->SetOnViewLighting(viewLighting);
    if (m_options.m_deferred && m_dummy->m_debugDeferredLights)
        SetDeferredLightsOnViewLighting(viewLighting, m_sceneCentre, m_sceneRadius, dt);

    m_scene->Update(dt);

    #ifdef TERRAIN_TEST
    m_cullables->Update();
    m_landscapeSceneObject->Update(dt, m_defaultGlobalLights->GetGlobalLight().m_vector); // TODO: this shouldn't exist!
    #endif

    #ifdef SKINANDBONES_REF_TEST
    DirectX::XMMATRIX objRot = DirectX::XMMatrixRotationRollPitchYaw(0.5f, 0, 0.5f);
    obj->SetLocalMatrix(objRot);
    #endif

    #ifdef TWEAK_ENABLED
    TweakSystem::Get().Poll();
    #endif

    glm::vec2 resolution((float)oldWidth, (float)oldHeight);
    resolution /= (m_options.m_halfRes ? 2.0f : 1.0f);
    m_dtSmoother.Update(dt);
    dt = m_dtSmoother.Get();
    m_debugPass->SetStats(lastFrameStats, resolution); // render stats

    PassTimingVector timings;
    m_device->PopulatePassTimings(timings); // on vulkan this information is actually updated after BeginFrame(), but a little latency seems ok
    m_debugPass->SetPassTimings(timings);

    m_device->BeginFrame();

    m_scene->ApplySceneLightsToViewLighting(m_device->GetLightingConfig(), viewLighting);

    #ifdef TERRAIN_TEST
    m_reflectionSceneRenderPass->Configure(m_reflectionView, m_camera, m_scene, viewLighting);
    #endif

    #ifdef USE_SHADOWS
    // TODO: this code should move out to landscape, or similar
    bool hitPlane = false;
    if (m_shadowSceneRenderPass->CastForZFar())
    {
        const glm::vec3 groundPlane(0, 0.5f, 0); // elevated slightly
        const glm::vec3 up(0, 1, 0);

        glm::vec3 hitPos;
        float maxDist = 0.0f;
#if 1
        // cast a ray along the centre of top face of the frustum and see if that hits 
        // (basically this improves 'looking down' case - looking accross is still awful as we don't yaw)
        glm::matrix viewProj = glm::mul(m_camera->GetViewMatrix(), m_camera->GetProjMatrix());
        glm::matrix inverseViewProj = glm::inverse(viewProj);
        glm::vec4 viewTopRay = glm::vec4(0, 1, 1, 1); // x=centre y=top z=far
        glm::vec4 v4 = inverseViewProj * viewTopRay;
        glm::vec3 v3 = v4 / v4.w;

        float time;
        if (glm::intersectRayPlane(m_camera->GetEyePos(), v3, groundPlane, up, time))
        {
            glm::vec3 ray(v3 - m_camera->GetEyePos());
            float dist = glm::length(ray) * time;
            hitPos = m_camera->GetEyePos() + v3 * time;
            maxDist = std::min(dist, 20.0f);
        }
#elif 1
        // use all the points on the far plane; can be better, but once top plane doesn't hit we get near plane hits which don't help
        glm::vec3 frustumPoints[8];
        Camera::CalculateFrustumParams frustumParams;
        frustumParams.useLegacy = false;
        m_camera->CalculateFrustumPoints(frustumPoints, frustumParams);
        for (int i = 0; i < 4; i++)
        {
            const glm::vec3& pointNear = frustumPoints[i];
            const glm::vec3& pointFar = frustumPoints[i + 4] * 100000.0f;
            glm::vec3 dir = pointNear - pointFar;
            float castLength = glm::length(dir);

            float time;
            if (glm::intersectRayPlane(pointNear, pointFar, groundPlane, up, time))
            {
                float dist = time * castLength;

                if (dist > maxDist)
                {
                    hitPos = pointNear + dir * time;
                    maxDist = dist;
                }
            }
        }
        maxDist = std::min(maxDist, 20.0f);
#else
        const float lookScale = 20.0f;
        glm::vec3 lookDir = glm::normalize(m_camera->GetAtPos() - m_camera->GetEyePos());
        float time;
        if (glm::intersectRayPlane(m_camera->GetEyePos(), lookDir * lookScale, groundPlane, up, time))
        {
            maxDist = time * lookScale;
            hitPos = m_camera->GetEyePos() + (lookDir * maxDist);
        }
#endif
        if (maxDist)
        {
            Log("hit at dist %.02f\n", maxDist);
            m_debugPass->SetHitPos(true, hitPos);
            m_shadowSceneRenderPass->OverrideZFar(maxDist);
            hitPlane = true;
        }
    }
    if (!hitPlane)
        m_debugPass->SetHitPos(false, glm::vec3(0));

    const Light& globalLight = m_defaultGlobalLights->GetGlobalLight();
    Camera lightCamera;
    globalLight.SetupLightCamera(m_camera, lightCamera);
    m_shadowSceneRenderPass->Configure(m_mainView, &lightCamera, m_scene, viewLighting);
    m_debugPass->SetShadowCameraMatrix(glm::inverse(lightCamera.GetViewMatrix()));
    m_debugPass->SetLightCamera(&lightCamera);
    #endif

    m_mainSceneRenderPass->Configure(m_mainView, m_camera, m_scene, viewLighting);
#endif

    // we need a Pass, but if we wrap the pass inside the View
    // - you're forced to use Views, which wasn't the design i wanted
    // - you can't add you own debug rendering
    m_passChain->Begin(m_device);
    {
        //mainView.Render(&device, &camera, scene, viewLighting);

        // debug rendering moved to DebugPostProcess
    }
    m_passChain->PostProcessAndEnd(m_device);

	// present
    {
        Timer presentTimer;
        m_device->Present(false); // TODO: can we remove this flag?
        frameStatsHelper.SetPresentTime(presentTimer.Update());
    }

    #ifdef TERRAIN_TEST
    //device.PopDebugEvent();
    #endif

#ifdef USE_STUB_PASS
#else
    // i think this is really just a redundant debug now
    if (Input::Held('R') || m_dummy->m_needsReload)
    {
        m_dummy->m_needsReload = false;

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
    m_device->UnregisterInitable(m_debugPass);

#ifdef USE_STUB_PASS
    delete m_passChain;
    delete m_device;
#else
    delete m_defaultGlobalLights;
    delete m_cameraInputViewportCallback;
    delete m_scene;
    delete m_dummy;
    delete m_passChain;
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

        //Sphere::Queue(light->m_vector, light->m_radius, true); << outside View, won't work << nb. lights can be rendered by LIGHT_RENDER_MARKERS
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
