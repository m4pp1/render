# History
This is a dx11 renderer i wrote during a 6 month sabbatical and subsequently updated for vulkan during holidays.

It is not good, it is a learning exercise, sorry ;)

# Beware
see https://github.com/m4pp1/public/blob/main/BEWARE.md

# Pre-flight checks
* Some newish CMake installed, I'm using 3.22.1
* Vulkan-SDK (https://vulkan.lunarg.com/sdk/home), at time of writing I'm using 1.3.239.0. Env var VULKAN_SDK is assumed to be set

# Syncing
From some local directory 
```
  # clone repo locally
  git clone https://github.com/m4pp1/render.git
  cd render
  # we have submodules
  git submodule init
  git submodule update
  # get cmake to produce your project, either of these
  make_vs_build.bat # will produce build/render_dx11.sln (which confusingly has both dx11 and vulkan projects inside)
  make_android_build.bat # will produce something android studio can load
```
You'll need sample data, see data/readme.txt

# Holla
* https://vulkan-tutorial.com/ - vulkan reference
* https://github.com/KhronosGroup/Vulkan-Samples - lots of the android and cmake setup come from here
* The submodules I use, and anything in contrib/

# Features
* DX11 and Vulkan renderer. Vulkan leads (generally defines api). Android support
* Deferred renderer
* Model loader (primarily via AssImp, I wrote a .dae loader before and that alone was enough effort. I want lots of models easily!) w/ animation support
* Skeletal view, scene, object, camera abstraction
* Platform neutral render graph
