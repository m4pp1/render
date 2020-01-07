this is a bit weird, so here's an explanation

- VulkanDevice.cpp: 
    basic ctor/dtor Device implementation

- VulkanDevice*.cpp: 
    chunks of Device implementation, grouped by purpose
    to try to avoid having one monolithic Device.cpp,
    while also to try to avoid having a tonne of proxy functions onto 'class Vulkan'

- Vulkan.cpp/h: 
    basically all static data which you can reference
    as efficiently as possible by VulkanDevice*

- Derived/*
    vulkan implementations of RenderAPI/Base/* classes

- Abstractions/*:
    helper classes, generally these are a lightweight wrapper around vulkan handles
    
    if a group of vulkan methods share a 'first parameter' type, 
    that implies a functional grouping and i make a class
