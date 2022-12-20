@echo off
echo chunk of android stuff was based on vulkan-samples, periodically may need to pull in some of their changes
echo prior to this, to clean: delete build\android_gradle (possibly leave local.properties)
echo may need some env, see https://github.com/KhronosGroup/Vulkan-Samples/blob/master/docs/build.md#android
call bldsys\scripts\generate_android_gradle.bat
echo now in android studio, 
echo - open [root]\build\android_gradle
echo - file-project structure-sdk location-set ndk path
echo - build
