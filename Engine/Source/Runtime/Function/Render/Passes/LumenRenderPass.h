#pragma once
#include <Common.h>
#include <Runtime/Function/Render/RenderPass.h>
#include <d3d12.h>

NAMESPACE_XYH_BEGIN

//struct ST_TestPerframeStorageBufferObject;
//class RHIBuffer;
class D3D12Texture;

class LumenRenderPass : public RenderPass
{
public:
	void Initialize(const ST_RenderPassInitInfo* initInfo) override final;

	void Draw() override;

	// 交换链重新创建时需要处理的操作
	void UpdateAfterFramebufferRecreate();

	// 准备部分数据
	void PreparePassData(std::shared_ptr<RenderResourceBase> renderResource) override final;

	RHIBuffer* InitBufferFromFile(LPCTSTR inResourceName, LPCSTR inFilePath);

private:

	// 每帧用到的通用数据（全局数据）
	ST_TestPerframeStorageBufferObject m_perframeStorageBufferObj{};

	// lumen 延迟渲染管线
	RHIBuffer* m_cubePositionBuffer = nullptr;
	RHIBuffer* m_cubeIndexBuffer = nullptr;
	RHIBuffer* m_cubeAttributeBuffer = nullptr;

	RHIBuffer* m_globalConstantsBuffer = nullptr;

	D3D12Texture* m_sceneDepthZ = nullptr;
	D3D12Texture* m_sceneColor = nullptr;

	D3D12Texture* m_GBufferA = nullptr;
	D3D12Texture* m_GBufferB = nullptr;
	D3D12Texture* m_GBufferC = nullptr;
};

NAMESPACE_XYH_END