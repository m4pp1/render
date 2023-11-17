@echo off

echo Note: Majority of Android stuff was based on Vulkan-Samples, periodically may need to pull in some of their changes
echo May need some env, see https://github.com/KhronosGroup/Vulkan-Samples/blob/master/docs/build.md#android
echo.
rem not necessary, see "sync project" remark below
rem echo Quit Android Studio if running (or close project)
rem pause

rem delete everything in build\android_gradle except local.properties
rem Note: local.properties only needs to contain sdk.dir, eg. sdk.dir=C\:\\Users\\mappy\\AppData\\Local\\Android\\Sdk
rem ndk path is now configured in gradle file, should not be manually set in editor
rmdir /q /s build\android_gradle\.gradle 2> NUL
rmdir /q /s build\android_gradle\.idea 2> NUL
rmdir /q /s build\android_gradle\app 2> NUL
rmdir /q /s build\android_gradle\gradle 2> NUL
del /q build\android_gradle\build.gradle 2> NUL
del /q build\android_gradle\gradle.properties 2> NUL
del /q build\android_gradle\gradlew 2> NUL
del /q build\android_gradle\gradlew.bat 2> NUL
del /q build\android_gradle\settings.gradle 2> NUL

rem generate gradle
echo.
call bldsys\scripts\generate_android_gradle.bat

rem notes
echo.
echo Open project in Android Studio and build (or, if already open, click "Sync project with gradle files" button on toolbar)
echo Note: Some Ninja-based CMake output won't appear in build log, 
echo Check build\android_gradle\app\build-native\Debug\4t431un2\arm64-v8a\android_gradle_build_stdout_targets.txt
