#pragma once
#include "VulkanCommon.h" // may regret this, but it'll save a lot of forward tedium
#include "Image.h"
#include "ImageView.h"
#include "ImageSampler.h"
#include "Buffer.h"

struct Vertex;

class Instance;
class WindowSurface;
class LogicalDevice;
class SwapChain;
class CommandPool;
class CommandBuffer;
