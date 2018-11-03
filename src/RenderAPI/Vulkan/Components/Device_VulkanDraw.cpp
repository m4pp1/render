#include "stdafx.h"
#include "RenderAPI/Vulkan/Device_Vulkan.h"
#include "RenderAPI/Core/Debug/Text.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"

void Vulkan::StubDrawBegin()
{
	VkResult result;

	// cpu/gpu sync
	m_swapChain.Sync();

	// get an image from the swap chain
	uint32_t imageIndex;
	result = m_swapChain.Acquire(imageIndex);

	if (result == VK_ERROR_OUT_OF_DATE_KHR)
	{
		RecreateSwapChain();
		return;
	}
	else
		assert(result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR);

	CommandBuffer* commandBuffer = m_swapChain.GetCommandBuffers()[imageIndex];

	// save for StubDrawEnd()
	m_acquiredImageIndex = imageIndex;
	m_currCommandBuffer = commandBuffer;

    VulkanMatrix_BeginFrame();

	BeginRecordCommandBuffer(
		commandBuffer,
		m_swapChain.GetFrameBuffer(imageIndex));
}

void Vulkan::StubDrawEnd(bool isQuitting)
{
    VulkanMatrix_EndFrame();

	EndRecordCommandBuffer(m_currCommandBuffer);

    if (isQuitting)
        return; // abort before the submit, it'll just fail anyway

	VkResult result = m_swapChain.Submit(m_acquiredImageIndex, m_currCommandBuffer->Get());

	if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || m_frameBufferResized)
	{
		m_frameBufferResized = false;
		RecreateSwapChain();
	}
	else
		assert(result == VK_SUCCESS);

	m_swapChain.NextFrame();

	m_currCommandBuffer = nullptr;
}

void Device::BeginFrame()
{
	gVulkan.StubDrawBegin();
}

void Device::BeginView(ViewVars* customViewVars)
{
	m_frameViewVars = customViewVars ? customViewVars : &m_defaultViewVars;

	/*
	// cheeky fixup as data is non-const (we could copy data instead)
	if (customViewVars)
	{
	if (customViewVars->m_depthStencilTexture == NULL)
	customViewVars->m_depthStencilTexture = m_defaultViewVars.m_depthStencilTexture;
	if (customViewVars->m_deferredLighting == NULL)
	customViewVars->m_deferredLighting = m_defaultViewVars.m_deferredLighting;
	}
	else
	{
	m_defaultViewVars.m_renderTargetTexture = m_effectStack->GetHead(this);
	}

	#ifdef DEFERRED_LIGHTING
	m_frameViewVars->m_deferredLighting->SetupMainPass(m_frameViewVars->m_depthStencilTexture);
	#else
	// set the render target as the back buffer
	assert(m_depthStencilTexture);

	Texture* head = m_effectStack->GetHead(this);
	Texture* mrt[] = { head };
	SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_depthStencilTexture);

	ClearRenderTarget(head, NULL);
	#endif

	ClearCurrentDepthStencil();

	Line::BeginFrame();
	Locators::BeginFrame();*/
	Text::BeginFrame(); // TODO: should be BeginView?
	/*Sphere::BeginFrame();*/
}

void Device::EndView()
{

}

void Device::Present(bool isQuitting)
{
	/*
	#ifdef NDEBUG
	#else
	if (m_depthStencilStateStack.size() != 1)
	{
	char buf[256];
	for (std::vector<DepthStencilStateAndStencilRef>::const_iterator iter = m_depthStencilStateStack.begin(); iter != m_depthStencilStateStack.end(); ++iter)
	{
	const DepthStencilStateAndStencilRef& ref = *iter;
	DepthStencilState* state = ref.m_state;
	DX11DepthStencilState* dxState = (DX11DepthStencilState*)state;

	GetDebugObjectName(dxState->m_state, buf, sizeof(buf));
	}
	assert(false);
	}
	#endif

	m_effectStack->Render(this);

	// render anything which should happen after the deferred render (eg. debug things)
	{
	ScopedDebugEvent overlay(this, "Debug overlay");

	// TODO: possibly SetRenderTargets() should ALWAYS do this?
	ClearShaderResources();

	// explicitly set back buffer and depth stencil
	Texture* mrt[] = { m_backBuffer };
	SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_mainDepthStencilTexture);

	//PushDepthStencilState(m_debugDepthStencilState, 0); // debugs render without depth test

	Line::RenderAll();
	Locators::RenderAll();*/
	Text::RenderAll();

	/*PushRasteriserState(m_wireframeRasteriserState);
	Sphere::RenderAll();
	PopRasteriserState();

	//PopDepthStencilState();
	}

	#ifdef DEBUG_DISABLE_FPS_CAP
	m_swapChain->Present(0, 0);
	#else
	m_swapChain->Present(1, 0);
	#endif
	*/

    gVulkan.StubDrawEnd(isQuitting);
}

void Device::Draw(UINT vertexCount, UINT startVertexLocation)
{
    /*m_immediateContext->Draw(vertexCount, startVertexLocation);*/
    gVulkan.m_currCommandBuffer->Draw(vertexCount);
}

void Device::DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation)
{
    /*m_immediateContext->DrawIndexed(vertexCount, startIndexLocation, baseVertexLocation);*/
    gVulkan.m_currCommandBuffer->DrawIndexed(vertexCount); // am i actually getting a vertex count or index count? (pretty sure it's an index count)
}

