#include "stdafx.h"
#include "System/Application.h"
#include "System/Log.h"
#include "System/Android/AndroidApplicationInitData.h"
#include "System/Android/AndroidFileSystem.h"
#include "System/Android/AndroidInput.h"
#include <jni.h>
#include <android_native_app_glue.h>
#include <unistd.h>

bool g_inited;
int g_borderTop, g_borderBot;

extern "C"
{
    // peculiar function name inherited from Vulkan-Samples
    JNIEXPORT void JNICALL
    Java_com_mappy_render_SampleLauncherActivity_initFilePath(JNIEnv *env, jobject thiz, jstring external_dir, jstring temp_dir)
    {
        const char *external_dir_cstr = env->GetStringUTFChars(external_dir, 0);
        std::string externalPath = std::string(external_dir_cstr) + "/data/";
        env->ReleaseStringUTFChars(external_dir, external_dir_cstr);

        const char *temp_dir_cstr = env->GetStringUTFChars(temp_dir, 0);
        std::string tempPath = std::string(temp_dir_cstr) + "/";
        env->ReleaseStringUTFChars(temp_dir, temp_dir_cstr);

        FileSystem::AndroidPreInit(externalPath.c_str(), tempPath.c_str());

        gApplication->LoadConfig();
    }

    JNIEXPORT jobjectArray JNICALL
    Java_com_mappy_render_SampleLauncherActivity_getSamples(JNIEnv *env, jobject thiz)
    {
        std::vector<std::string> samples;
        int ignoredDefaultSample = 0; // since we boot to a menu, this isn't as meaningful as on Windows
        gApplication->GatherSamples(samples, ignoredDefaultSample);

        jclass       c             = env->FindClass("com/mappy/render/Sample");
        /*jmethodID    constructor   = env->GetMethodID(c, "<init>", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V");*/
        jmethodID    constructor   = env->GetMethodID(c, "<init>", "(Ljava/lang/String;Ljava/lang/String;)V");
        jobjectArray j_sample_list = env->NewObjectArray(samples.size(), c, 0);

        for (int sample_index = 0; sample_index < samples.size(); sample_index++)
        {
            std::string sampleID = std::to_string(sample_index);
            const std::string& sampleName = samples[sample_index];

            jstring id       = env->NewStringUTF(sampleID.c_str());
            jstring name     = env->NewStringUTF(sampleName.c_str());
            jstring description = env->NewStringUTF("a sample");

            env->SetObjectArrayElement(j_sample_list, sample_index, env->NewObject(c, constructor, id, name/*, description*/));
        }

        return j_sample_list;
    }

    JNIEXPORT jobjectArray JNICALL
    Java_com_mappy_render_SampleLauncherActivity_getOptions(JNIEnv *env, jobject thiz)
    {
        const std::vector<ApplicationOption>& options = gApplication->GetOptions();

        jclass       c             = env->FindClass("com/mappy/render/Option");
        jmethodID    constructor   = env->GetMethodID(c, "<init>", "(Ljava/lang/String;Ljava/lang/String;Z)V"); // http://journals.ecs.soton.ac.uk/java/tutorial/native1.1/implementing/method.html
        jobjectArray j_sample_list = env->NewObjectArray(options.size(), c, 0);

        for (int i = 0; i < options.size(); i++)
        {
            const ApplicationOption& option = options[i];
            jstring arg = env->NewStringUTF(option.m_arg);
            jstring text = env->NewStringUTF(option.m_text);
            jboolean state = static_cast<jboolean>(option.m_state);

            env->SetObjectArrayElement(j_sample_list, i, env->NewObject(c, constructor, arg, text, state));
        }

        return j_sample_list;
    }

    JNIEXPORT void JNICALL
    Java_com_mappy_render_SampleLauncherActivity_setInsets(JNIEnv *env, jobject thiz, int borderTop, int borderBot)
    {
        g_borderTop = borderTop;
        g_borderBot = borderBot;
        // TODO: some mechanic to update this dynamically, ie. after Init() is called
    }

    JNIEXPORT void JNICALL
    Java_com_mappy_render_SampleLauncherActivity_sendArguments(JNIEnv *env, jobject thiz, jobjectArray arg_strings)
    {
        std::vector<std::string> args;

        for (int i = 0; i < env->GetArrayLength(arg_strings); i++)
        {
            jstring arg_string = (jstring)(env->GetObjectArrayElement(arg_strings, i));

            const char *arg = env->GetStringUTFChars(arg_string, 0);

            args.push_back(std::string(arg));

            env->ReleaseStringUTFChars(arg_string, arg);
        }

        gApplication->SetArguments(args);
    }
}

static void Init(android_app *state)
{
    AndroidApplicationInitData initData;
    initData.m_displayW = ANativeWindow_getWidth( state->window);
    initData.m_displayH = ANativeWindow_getHeight(state->window);
    initData.m_nativeWindow = state->window;
    initData.m_borderTop = g_borderTop;
    initData.m_borderBot = g_borderBot;

    Log("calling Init()");
    bool ok = gApplication->Init(initData, sizeof(initData));
    assert(ok);

    // file i/o test
    FILE* fin = fopen("readme.txt", "rt");
    if (fin)
    {
        char buf[512];
        while(fgets(buf, sizeof(buf), fin))
        {
            Log(buf);
        }
        fclose(fin);
    }

    g_inited = true;
}

static void Done(android_app *state)
{
    Log("calling Done()");
    gApplication->Done();
    g_inited = false;
}

// https://github.com/LunarG/VulkanSamples/blob/master/Sample-Programs/Hologram/ShellAndroid.cpp
// handles APP_CMD_INIT_WINDOW, APP_CMD_TERM_WINDOW, APP_CMD_WINDOW_RESIZED, APP_CMD_STOP
// but Vulkan-Samples just handles
// INIT_WINDOW, CONTENT_RECT_CHANGED, GAINED_FOCUS, LOST_FOCUS
static void onAppCmd(android_app *state, int32_t cmd)
{
    switch(cmd)
    {
        case APP_CMD_INIT_WINDOW:
            Log("APP_CMD_INIT_WINDOW");
            assert(g_inited == false);
            Init(state);
            //create_context();
            //resize_swapchain(0, 0);
            break;
        case APP_CMD_TERM_WINDOW:
            Log("APP_CMD_TERM_WINDOW");
            assert(g_inited);
            Done(state);
            //destroy_context();
            break;
        case APP_CMD_WINDOW_RESIZED:
            Log("APP_CMD_WINDOW_RESIZED");
            //resize_swapchain(0, 0);
            break;
        /* this just seems to be irrevocably breaking us when we switch away
        case APP_CMD_STOP:
            Log("APP_CMD_STOP");
            ANativeActivity_finish(state->activity);
            break;
        */
        default:
            break;
    }
}

void android_main(android_app *state)
{
    g_inited = false;
    state->onAppCmd = onAppCmd;
    state->onInputEvent = Input::onInputEvent;

    Log("in android_main()");
    while (true)
    {
        // really, this is a windows hack, but call for consistency
        if (g_inited)
            gApplication->PreTick();

        // android keepalive
        // thanks https://github.com/LunarG/VulkanSamples/blob/master/Sample-Programs/Hologram/ShellAndroid.cpp
        struct android_poll_source *source;
        while (true) {
            int timeout = (/*settings_.animate && */state->window) ? 0 : -1;

            if (ALooper_pollAll(timeout, nullptr, nullptr, reinterpret_cast<void **>(&source)) < 0)
                break;

            if (source)
                source->process(/*&app_*/state, source);

            if (state->destroyRequested)
                break;
        }

        if (state->destroyRequested)
        {
            Log("destroyRequested");
            break;
        }

        // update application
        if (g_inited)
        {
            ApplicationTickData tickData;

            if (gApplication->Tick(tickData) == false)
            {
                Log("gApplication requested quit");
                break;
            }
        }
    }

    if (g_inited)
        Done(state);

    ANativeActivity_finish(state->activity);

    Log("left android_main()");
}
