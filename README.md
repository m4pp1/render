# history
this is a dx11 renderer i wrote during a 6 month sabbatical and subsequently updated for vulkan during holidays.

it is not good, it is a learning exercise, sorry ;)

# pre-flight checks
* some newish cmake installed, i'm using 3.22.1
* vulkan-sdk (https://vulkan.lunarg.com/sdk/home), at time of writing i'm using 1.3.239.0. env var VULKAN_SDK is assumed to be set

# syncing
from some locally directory 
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

# holla
* https://github.com/KhronosGroup/Vulkan-Samples # lots of the android and cmake setup come from here
* the submodules i use, and anything in contrib/

# features
* RenderAPI/ # abstraction of a dx11 and vulkan renderer. vulkan leads (generally defines api). runs on android
* Renderer/ # where possible anything else is implemented outside RenderAPI, eg
  * deferred renderer
  * model loader (primarily via assimp, i wrote a dae loader before and that alone was enough effort. i want lots of models easily!)
  * very basic view, scene, object, camera abstraction
  * platform neutral render graph
* DemoApplication/
  * let's pretend that everything isn't implicitly tied to this
* System/
  * system abstraction: Windows and Android
* Tweak/
  * interface for a conceptually platform neutral runtime value tweaker
  * win32 implementation, would probably move this to imgui
  
