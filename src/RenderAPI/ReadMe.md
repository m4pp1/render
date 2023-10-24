*   Base: base classes intended to be derived by platform implementations.

    For many, these are essentially handles (ie. no public interface)
    and functions are called via methods in Device

    Each is generally created through a setup *struct*.
    when non-trivial, these have their own file.

*   DX11 and Vulkan: platform implementations, implements Device.h and provides
    classes derived from Base/

*   Core: design intention is to keep the Core as lightweight as possible
    and keep 'optional extensions' in Renderer/ instead
