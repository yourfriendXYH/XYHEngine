#include "LumenRenderPass.h"
#include <Runtime/Function/Render/Interface/OpenGL/Util.h>
#include <Runtime/Function/Render/Interface/DX12/D3D12RHI.h>
#include <Runtime/Function/Render/Interface/DX12/D3D12Resources.h>
#include "PreZ.h"
#include "BasePass.h"
#include "DirectionalLighting.h"

NAMESPACE_XYH_BEGIN

void LumenRenderPass::Initialize(const ST_RenderPassInitInfo* initInfo)
{
	D3D12RHI* pD3D12RHI = static_cast<D3D12RHI*>(m_pRHI.get());

	int bufferWidth = (((UINT)m_pRHI->m_viewport.m_width + 8 - 1) / 8) * 8;	//960
	int bufferHeight = (((UINT)m_pRHI->m_viewport.m_height + 7) / 8) * 8;	//544

	const RHIBufferCreateDesc desc = RHIBufferCreateDesc::CreateNull("").AddUsage(EBufferUsageFlags::UniformBuffer | EBufferUsageFlags::AnyDynamic).SetSize(sizeof(ST_TestPerframeStorageBufferObject)).DetermineInitialState();
	ST_RHIBufferInitializer bufferInit = m_pRHI->RHICreateBufferInitializer(desc);
	m_globalConstantsBuffer = bufferInit.buffer;

	D3D12_DESCRIPTOR_HEAP_DESC descriptorHeapDesc{};
	descriptorHeapDesc.NumDescriptors = 10000;
	descriptorHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	descriptorHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
	pD3D12RHI->GetDevice()->CreateDescriptorHeap(&descriptorHeapDesc, IID_PPV_ARGS(&pD3D12RHI->m_globalResourceHeap));

	// RHI实现
	m_cubePositionBuffer = InitBufferFromFile(L"CubePosition", "Engine/Resource/PositionOnly.data");
	m_cubeIndexBuffer = InitBufferFromFile(L"CubeIndex", "Engine/Resource/IndexBuffer.data");
	m_cubeAttributeBuffer = InitBufferFromFile(L"CubeAttribute", "Engine/Resource/TangentAndNormal.data");

	m_sceneDepthZ = pD3D12RHI->Init2DRTImage(
		bufferWidth,
		bufferHeight,
		0,
		DXGI_FORMAT_R32G8X24_TYPELESS,
		DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS,
		DXGI_FORMAT_D32_FLOAT_S8X24_UINT,
		D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL,
		{ DXGI_FORMAT_D32_FLOAT_S8X24_UINT, {0.0f, 0} }
	);

	m_sceneColor = pD3D12RHI->Init2DRTImage(
		bufferWidth,
		bufferHeight,
		0,
		DXGI_FORMAT_R16G16B16A16_FLOAT,
		DXGI_FORMAT_R16G16B16A16_FLOAT,
		DXGI_FORMAT_R16G16B16A16_FLOAT,
		D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
		{ DXGI_FORMAT_R16G16B16A16_FLOAT, {0.0f, 0.0f, 0.0f, 1.0f} }
	);

	m_GBufferA = pD3D12RHI->Init2DRTImage(
		bufferWidth,
		bufferHeight,
		0,
		DXGI_FORMAT_R10G10B10A2_UNORM,
		DXGI_FORMAT_R10G10B10A2_UNORM,
		DXGI_FORMAT_R10G10B10A2_UNORM,
		D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
		{ DXGI_FORMAT_R10G10B10A2_UNORM, {0.0f, 0.0f, 0.0f, 0.0f} }
	);

	m_GBufferB = pD3D12RHI->Init2DRTImage(
		bufferWidth,
		bufferHeight,
		0,
		DXGI_FORMAT_R8G8B8A8_TYPELESS,
		DXGI_FORMAT_R8G8B8A8_UNORM,
		DXGI_FORMAT_R8G8B8A8_UNORM,
		D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
		{ DXGI_FORMAT_R8G8B8A8_UNORM, {0.0f, 0.0f, 0.0f, 0.0f} }
	);

	m_GBufferC = pD3D12RHI->Init2DRTImage(
		bufferWidth,
		bufferHeight,
		0,
		DXGI_FORMAT_R8G8B8A8_TYPELESS,
		DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
		DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
		D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
		{ DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, {0.0f, 0.0f, 0.0f, 0.0f} }
	);

	// PreZ
	InitPreZPass(m_pRHI, m_globalConstantsBuffer, m_cubePositionBuffer, m_cubeAttributeBuffer, m_cubeIndexBuffer, m_sceneDepthZ);

	// GBuffer
	InitBasePass(
		m_pRHI,
		m_globalConstantsBuffer, m_cubePositionBuffer, m_cubeAttributeBuffer, m_cubeIndexBuffer,
		m_sceneColor, m_sceneDepthZ,
		m_GBufferA, m_GBufferB, m_GBufferC
	);

	InitDirectionalLightingPass(
		m_pRHI,
		m_globalConstantsBuffer,
		m_sceneColor, m_sceneDepthZ,
		m_GBufferA, m_GBufferB, m_GBufferC
	);

	pD3D12RHI->SubmitRendering(nullptr);
	pD3D12RHI->WaitForFences();
	pD3D12RHI->ResetCommandPool();

}

void LumenRenderPass::Draw()
{
	D3D12RHI* pD3D12RHI = static_cast<D3D12RHI*>(m_pRHI.get());
	// 模型矩阵
	m_perframeStorageBufferObj.modelMatrices[0] = Matrix4x4::IDENTITY.buildScaleMatrix(10.0f, 10.0f, 0.1f).transpose();
	m_perframeStorageBufferObj.modelMatrices[1] = Matrix4x4::IDENTITY.buildScaleMatrix(10.0f, 10.0f, 0.1f);
	m_perframeStorageBufferObj.modelMatrices[1].setTrans(Vector3(0.0f, 0.0f, 500.0f));	// z方向平移500
	m_perframeStorageBufferObj.modelMatrices[1] = m_perframeStorageBufferObj.modelMatrices[1].transpose();
	// 法线矩阵
	m_perframeStorageBufferObj.ITModelMatrix[0] = m_perframeStorageBufferObj.modelMatrices[0].inverse().transpose();
	m_perframeStorageBufferObj.ITModelMatrix[1] = m_perframeStorageBufferObj.modelMatrices[1].inverse().transpose();

	D3D12Util::UpdateConstantBuffer(((D3D12Buffer*)m_globalConstantsBuffer)->m_resource, &m_perframeStorageBufferObj, sizeof(ST_TestPerframeStorageBufferObject));

	pD3D12RHI->GetGraphicsCommandList()->SetDescriptorHeaps(1, &pD3D12RHI->m_globalResourceHeap);

	ExecutePreZPass(m_pRHI);

	ExecuteBasePass(m_pRHI);

	ExecuteDirectionalLightingPass(m_pRHI);
}

void LumenRenderPass::PreparePassData(std::shared_ptr<RenderResourceBase> renderResource)
{
	const RenderResource* resource = static_cast<const RenderResource*>(renderResource.get());
	if (nullptr != resource)
	{
		m_perframeStorageBufferObj.m_projViewMatrix = resource->m_meshPerframeStorageBufferObject.m_projViewMatrix.transpose();
		m_perframeStorageBufferObj.m_projMatrix = resource->m_meshPerframeStorageBufferObject.m_projMatrix.transpose();
		m_perframeStorageBufferObj.m_viewMatrix = resource->m_meshPerframeStorageBufferObject.m_viewMatrix.transpose();
		m_perframeStorageBufferObj.m_viewMatrixWithoutTranslate = resource->m_meshPerframeStorageBufferObject.m_viewMatrixWithoutTranslate.transpose();
		m_perframeStorageBufferObj.m_cameraPositionWS = Vector4(resource->m_meshPerframeStorageBufferObject.m_cameraPosition, 1.0f);
		m_perframeStorageBufferObj.m_viewDirectionWS = Vector4(resource->m_meshPerframeStorageBufferObject.m_viewDirection, 0.0f);
	}
}

RHIBuffer* LumenRenderPass::InitBufferFromFile(LPCTSTR inResourceName, LPCSTR inFilePath)
{
	D3D12RHI* pD3D12RHI = static_cast<D3D12RHI*>(m_pRHI.get());

	size_t fileSize = 0;
	unsigned char* fileContent = LoadFileContent(inFilePath, fileSize);
	const RHIBufferCreateDesc desc = RHIBufferCreateDesc::CreateNull("").AddUsage(EBufferUsageFlags::UnorderedAccess).SetSize(fileSize).DetermineInitialState();

	ST_RHIBufferInitializer bufferInit = m_pRHI->RHICreateBufferInitializer(desc);
	pD3D12RHI->UploadDataToGPUBuffer(bufferInit.buffer, fileContent, (int)fileSize);
	delete[] fileContent;
	return bufferInit.buffer;
}

NAMESPACE_XYH_END


