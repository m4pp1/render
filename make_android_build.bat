@echo off
call bldsys\scripts\generate_android_gradle.bat
echo now in android studio, 
echo - open <root>\build\android_gradle
echo - file -> project structure -> sdk location -> set ndk path
echo - build
