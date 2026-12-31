#include "RenderPass.h"
#include "Interface/RHI.h"
#include <Runtime/Function/Render/Interface/OpenGL/OpenGLUtil.h>
#include "Interface/Vulkan/VulkanRHI.h"
#include "Interface/DX12/D3D12RHI.h"
#include "RenderResource.h"
#include <Runtime/Function/Render/Interface/OpenGL/Util.h>
#include <Runtime/Function/Render/Interface/OpenGL/OpenGLRHIResource.h>
#include "Interface/DX12/D3D12Util.h"

XYH::ST_VisibleNodes XYH::RenderPass::s_visibleNodes;

NAMESPACE_XYH_BEGIN

RenderPass::RenderPass(std::shared_ptr<RHI> inRHI, ERenderPassType renderPassType, const char* name)
	:
	m_rhi(inRHI),
	m_renderPassType(renderPassType),
	m_name(name)
{
}

void RenderPass::Initialize(const ST_RenderPassInitInfo* initInfo)
{
	m_pGlobalRenderResource = &(std::static_pointer_cast<RenderResource>(m_pRenderResource)->m_globalRenderResource);
}

void RenderPass::PostInitialize()
{
}

void RenderPass::Build(uint32_t width, uint32_t height)
{
	switch (m_renderPassType)
	{
	case XYH::ERenderPassType::ERPT_GRAPHICS:
	{
		m_viewportWidth = width;
		m_viewportHeight = height;
	}
	break;
	case XYH::ERenderPassType::ERPT_COMPUTE:
	{

	}
	break;
	default:
		break;
	}
}

void RenderPass::Execute(RHIBuffer* pIndirectBuffer)
{
	if (m_renderPassType == ERenderPassType::ERPT_GRAPHICS)	// 图形绘制
	{
		if (nullptr != pIndirectBuffer)
		{
#ifdef USE_OPENGL
			SCOPED_EVENT(m_name.c_str());
			OGL_CALL(glViewport(0, 0, m_viewportWidth, m_viewportHeight));
			OGL_CALL(glFrontFace(GL_CW));
			OGL_CALL(glUseProgram(((OpenGLShader*)m_pGraphicsShader)->GetResource()));
			// UBO
			int uboSlot = 0;
			for (auto pUniformBuffer : m_uniformBuffers)
			{
				OGL_CALL(glUniformBlockBinding(((OpenGLShader*)m_pGraphicsShader)->GetResource(), pUniformBuffer->m_binding, uboSlot));
				OGL_CALL(glBindBufferBase(GL_UNIFORM_BUFFER, uboSlot++, ((OpenGLBuffer*)pUniformBuffer->m_pBuffer)->GetResource()));
			}
			// SSBO
			for (auto pStorageBuffer : m_inputBuffers)
			{
				OGL_CALL(glBindBufferBase(GL_SHADER_STORAGE_BUFFER, pStorageBuffer->m_binding, ((OpenGLBuffer*)pStorageBuffer->m_pBuffer)->GetResource()));
			}
			// 绘制
			OGL_CALL(glBindBuffer(GL_DRAW_INDIRECT_BUFFER, ((OpenGLBuffer*)pIndirectBuffer)->GetResource()));
			OGL_CALL(glDrawArraysIndirect(GL_TRIANGLES, nullptr));
			// 解绑
			for (auto pStorageBuffer : m_inputBuffers)
			{
				OGL_CALL(glBindBufferBase(GL_SHADER_STORAGE_BUFFER, pStorageBuffer->m_binding, 0));
			}
			OGL_CALL(glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT));
			OGL_CALL(glFlush());
#endif // USE_OPENGL
		}
		else
		{

		}
	}
	else if (m_renderPassType == ERenderPassType::ERPT_COMPUTE)	// 计算
	{
#ifdef USE_OPENGL
		SCOPED_EVENT(m_name.c_str());
		OGL_CALL(glUseProgram(((OpenGLShader*)m_pComputeShader)->GetResource()));
		int uboSlot = 0;
		// UBO
		for (auto pUniformBuffer : m_uniformBuffers)
		{
			OGL_CALL(glUniformBlockBinding(((OpenGLShader*)m_pComputeShader)->GetResource(), pUniformBuffer->m_binding, uboSlot));
			OGL_CALL(glBindBufferBase(GL_UNIFORM_BUFFER, uboSlot++, ((OpenGLBuffer*)pUniformBuffer->m_pBuffer)->GetResource()));
		}
		// SSBO
		for (auto pStorageBuffer : m_inputBuffers)
		{
			OGL_CALL(glBindBufferBase(GL_SHADER_STORAGE_BUFFER, pStorageBuffer->m_binding, ((OpenGLBuffer*)pStorageBuffer->m_pBuffer)->GetResource()));
		}
		// Texture
		for (auto pImageRes : m_inputTextures)
		{
			OGL_CALL(glBindImageTexture(pImageRes->m_binding, ((OpenGLImage*)pImageRes->m_pImage)->GetResource(), 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA32F));
		}
		// 计算
		OGL_CALL(glDispatchCompute(m_dispatchX, m_dispatchY, m_dispatchZ));
		// 解绑
		for (auto pStorageBuffer : m_inputBuffers)
		{
			OGL_CALL(glBindBufferBase(GL_SHADER_STORAGE_BUFFER, pStorageBuffer->m_binding, 0));
		}
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		glFlush();
#endif // USE_OPENGL
	}
}

void RenderPass::Draw()
{
}

RHIRenderPass* RenderPass::GetRenderPass() const
{
	return m_framebuffer.m_pRenderPass;
}

std::vector<RHIImageView*> RenderPass::GetFramebufferImageViews() const
{
	std::vector<RHIImageView*> imageViews;
	for (const auto& attch : m_framebuffer.m_attachments)
	{
		imageViews.push_back(attch.m_pView);
	}
	return imageViews;
}

std::vector<RHIDescriptorSetLayout*> RenderPass::GetDescriptorSetLayouts() const
{
	std::vector<RHIDescriptorSetLayout*> layouts;
	for (const auto& descriptor : m_descriptorInfos)
	{
		layouts.push_back(descriptor.m_pDescriptorSetLayout);
	}
	return layouts;
}

void RenderPass::SetGraphicsShader(const char* vertexShaderPath, const char* fragmentShaderPath)
{
	size_t fileSize = 0;
	unsigned char* fileContent = LoadFileContent(vertexShaderPath, fileSize);
	char* shaderCode = new char[fileSize + 1];
	memcpy(shaderCode, fileContent, fileSize);
	shaderCode[fileSize] = 0;
#ifdef USE_OPENGL
	GLuint vsshader = OpenGLUtil::CompileShader(GL_VERTEX_SHADER, shaderCode);
#endif
	delete[]shaderCode;
	delete[]fileContent;

	fileContent = LoadFileContent(fragmentShaderPath, fileSize);
	shaderCode = new char[fileSize + 1];
	memcpy(shaderCode, fileContent, fileSize);
	shaderCode[fileSize] = 0;
#ifdef USE_OPENGL
	GLuint fsshader = OpenGLUtil::CompileShader(GL_FRAGMENT_SHADER, shaderCode);
#endif
	delete[]shaderCode;
#ifdef USE_OPENGL
	GLuint shaderProgram = OpenGLUtil::CreateProgram(vsshader, fsshader);
	if (nullptr == m_pGraphicsShader)
	{
		m_pGraphicsShader = new OpenGLShader;
	}
	((OpenGLShader*)m_pGraphicsShader)->SetResource(shaderProgram);
#endif
}

void RenderPass::SetComputeShader(const char* computeShaderPath)
{
	size_t fileSize = 0;
	unsigned char* fileContent = LoadFileContent(computeShaderPath, fileSize);
	char* shaderCode = new char[fileSize + 1];
	memcpy(shaderCode, fileContent, fileSize);
	shaderCode[fileSize] = 0;

#ifdef USE_OPENGL
	GLuint shader = OpenGLUtil::CompileShader(GL_COMPUTE_SHADER, shaderCode);
	GLuint shaderProgram = OpenGLUtil::CreateProgram(shader);
	if (nullptr == m_pComputeShader)
	{
		m_pComputeShader = new OpenGLShader;
	}
	((OpenGLShader*)m_pComputeShader)->SetResource(shaderProgram);
	delete[]shaderCode;
	delete[]fileContent;
#endif // USE_OPENGL
}

void RenderPass::SetComputeImage(int binding, RHIImage* pImage, bool isOutputResource)
{
	ST_ImageResource* pImageResource = new ST_ImageResource;
	pImageResource->m_binding = binding;
	pImageResource->m_pImage = pImage;
	m_inputTextures.push_back(pImageResource);
	if (isOutputResource)	// 输出的纹理
	{
		m_outputTextures.push_back(pImageResource);
	}
}

void RenderPass::SetStorageBuffer(int binding, RHIBuffer* pBuffer, bool isOutputResource)
{
	ST_BufferResource* pBufferResource = new ST_BufferResource;
	pBufferResource->m_binding = binding;
	pBufferResource->m_pBuffer = pBuffer;
	m_inputBuffers.push_back(pBufferResource);
	if (isOutputResource)
	{
		m_outputBuffers.push_back(pBufferResource);
	}
}

void RenderPass::SetUniformBuffer(int binding, RHIBuffer* pBuffer)
{
	ST_BufferResource* pBufferResource = new ST_BufferResource;
	pBufferResource->m_binding = binding;
	pBufferResource->m_pBuffer = pBuffer;
	m_uniformBuffers.push_back(pBufferResource);
}

void RenderPass::SetComputeDispatchArgs(int x, int y, int z)
{
	m_dispatchX = x;
	m_dispatchY = y;
	m_dispatchZ = z;
}

void RenderPass::AddConstantBuffer(int inBinding, RHIBuffer* inBuffer, D3D12_SHADER_VISIBILITY inShaderVisibility, bool inUseRootParameter)
{
	if (inUseRootParameter)
	{
		D3D12_ROOT_PARAMETER rootParameter{};
		rootParameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
		rootParameter.ShaderVisibility = inShaderVisibility;
		rootParameter.Descriptor.RegisterSpace = 0;
		rootParameter.Descriptor.ShaderRegister = inBinding;
		m_rootParameterConfig.push_back(rootParameter);
		m_rootConstantBuffers.push_back({inBinding, inBuffer});
	}
}

void RenderPass::SetSRV2DResource(int inSlotIndex, int inBindingPoint, RHITexture* inResource, DXGI_FORMAT inFormat, D3D12_SHADER_VISIBILITY inShaderVisibility, int inMipLevels, int inMostDetailMip, bool inIsUpdate)
{
	D3D12_DESCRIPTOR_RANGE descriptorRange;
	descriptorRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descriptorRange.RegisterSpace = 0;
	descriptorRange.BaseShaderRegister = inBindingPoint;	//t
	descriptorRange.NumDescriptors = 1;
	descriptorRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = inFormat;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MostDetailedMip = inMostDetailMip;
	srvDesc.Texture2D.MipLevels = inMipLevels;

	if (inShaderVisibility == D3D12_SHADER_VISIBILITY_VERTEX)
	{
		m_descriptorTableConfigVS.push_back(descriptorRange);
		m_SRVsVS.push_back({ inSlotIndex, inBindingPoint, srvDesc, inResource });
	}
	else if (inShaderVisibility == D3D12_SHADER_VISIBILITY_PIXEL)
	{
		m_descriptorTableConfigPS.push_back(descriptorRange);
		m_SRVsPS.push_back({ inSlotIndex, inBindingPoint,srvDesc,inResource });
	}
	else if (inShaderVisibility == D3D12_SHADER_VISIBILITY_ALL)
	{
		if (inIsUpdate)
		{
			m_descriptorTableConfigAll[inSlotIndex] = descriptorRange;
			for (BindingSRV& srv : m_SRVsAll)
			{
				if (inSlotIndex == srv.m_slotIndex)
				{
					srv.m_SRVDesc = srvDesc;
					srv.m_resource = inResource;
					break;
				}
			}
		}
		else
		{
			m_descriptorTableConfigAll.push_back(descriptorRange);
			m_SRVsAll.push_back({ inSlotIndex, inBindingPoint,srvDesc,inResource });
		}
	}
}

void RenderPass::SetDSRT(RHITexture* inDSRT, D3D12_DSV_FLAGS inFlags)
{
	m_DSRT = inDSRT;

	D3D12RHI* d3d12RHI = dynamic_cast<D3D12RHI*>(m_rhi.lock().get());

	D3D12_DESCRIPTOR_HEAP_DESC descriptorHeapDesc{};
	descriptorHeapDesc.NumDescriptors = 1;
	descriptorHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
	d3d12RHI->GetDevice()->CreateDescriptorHeap(&descriptorHeapDesc, IID_PPV_ARGS(&m_DSVDescriptorHeap));

	D3D12_DEPTH_STENCIL_VIEW_DESC DSViewDesc{};
	DSViewDesc.Format = ((D3D12Texture*)inDSRT)->m_DSVFormat;
	DSViewDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
	DSViewDesc.Flags = inFlags;
	D3D12_CPU_DESCRIPTOR_HANDLE descriptorHeapHandle = m_DSVDescriptorHeap->GetCPUDescriptorHandleForHeapStart();
	d3d12RHI->GetDevice()->CreateDepthStencilView(((D3D12Texture*)inDSRT)->m_underlyingResource, &DSViewDesc, descriptorHeapHandle);
}

void RenderPass::SetColorRTCount(int inCount)
{
	D3D12RHI* d3d12RHI = dynamic_cast<D3D12RHI*>(m_rhi.lock().get());
	D3D12_DESCRIPTOR_HEAP_DESC d3dDescriptorHeapDescRTV = {};
	d3dDescriptorHeapDescRTV.NumDescriptors = inCount;
	d3dDescriptorHeapDescRTV.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	d3d12RHI->GetDevice()->CreateDescriptorHeap(&d3dDescriptorHeapDescRTV, IID_PPV_ARGS(&m_RTVDescriptorHeap));
	m_RTs.resize(inCount);
	m_RTBlendDescs.resize(inCount);
	m_RTHandles.resize(inCount);
}

void RenderPass::SetColorRT(int inIndex, RHITexture* inColorRT, D3D12_RENDER_TARGET_BLEND_DESC inRTBlendDesc)
{
	D3D12RHI* d3d12RHI = dynamic_cast<D3D12RHI*>(m_rhi.lock().get());

	D3D12_RENDER_TARGET_VIEW_DESC rtvDesc = {};
	rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
	rtvDesc.Format = ((D3D12Texture*)inColorRT)->m_RTVFormat;

	D3D12_CPU_DESCRIPTOR_HANDLE descriptorHeapHandle = m_RTVDescriptorHeap->GetCPUDescriptorHandleForHeapStart();
	descriptorHeapHandle.ptr += d3d12RHI->GetDevice()->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV) * inIndex;
	d3d12RHI->GetDevice()->CreateRenderTargetView(((D3D12Texture*)inColorRT)->m_underlyingResource, &rtvDesc, descriptorHeapHandle);

	m_RTs[inIndex] = inColorRT;
	m_RTBlendDescs[inIndex] = inRTBlendDesc;
	m_RTHandles[inIndex] = descriptorHeapHandle;
	if (inIndex == 0)
	{
		m_RT0 = inColorRT;
		m_RT0BlendDesc = inRTBlendDesc;
	}
}

void RenderPass::InitRootSignature()
{
	D3D12RHI* d3d12RHI = dynamic_cast<D3D12RHI*>(m_rhi.lock().get());
	if (!d3d12RHI)
		return;

	if (m_descriptorTableConfigVS.size() > 0)
	{
		D3D12_ROOT_PARAMETER rootParameter{};
		rootParameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		rootParameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
		rootParameter.DescriptorTable.pDescriptorRanges = m_descriptorTableConfigVS.data();
		m_rootParameterConfig.push_back(rootParameter);
	}

	if (m_descriptorTableConfigPS.size() > 0) {
		D3D12_ROOT_PARAMETER rootParameter = {};
		rootParameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		rootParameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
		rootParameter.DescriptorTable.pDescriptorRanges = m_descriptorTableConfigPS.data();
		rootParameter.DescriptorTable.NumDescriptorRanges = m_descriptorTableConfigPS.size();
		m_rootParameterConfig.push_back(rootParameter);
	}
	if (m_descriptorTableConfigAll.size() > 0) {
		D3D12_ROOT_PARAMETER rootParameter = {};
		rootParameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		rootParameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
		rootParameter.DescriptorTable.pDescriptorRanges = m_descriptorTableConfigAll.data();
		rootParameter.DescriptorTable.NumDescriptorRanges = m_descriptorTableConfigAll.size();
		m_rootParameterConfig.push_back(rootParameter);
	}

	D3D12_ROOT_SIGNATURE_DESC rootSignatureDesc = {};
	rootSignatureDesc.NumParameters = m_rootParameterConfig.size();
	rootSignatureDesc.pParameters = m_rootParameterConfig.data();
	rootSignatureDesc.NumStaticSamplers = m_staticSamplerDescs.size();
	rootSignatureDesc.pStaticSamplers = m_staticSamplerDescs.data();
	rootSignatureDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

	m_rootSignature = d3d12RHI->CreateRootSignature(rootSignatureDesc);
}

void RenderPass::PreExecute()
{
	D3D12RHI* d3d12RHI = dynamic_cast<D3D12RHI*>(m_rhi.lock().get());
	if (!d3d12RHI)
		return;

	if (m_outputResources.size() > 0)
	{
		std::vector<D3D12_RESOURCE_BARRIER> barriers;
		for (size_t i = 0; i < m_outputResources.size(); i++)
		{
			D3D12Buffer* resource = m_outputResources[i];
			barriers.push_back(D3D12Util::InitResourceBarrier(resource->m_resource, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_STATE_UNORDERED_ACCESS));
		}
		d3d12RHI->GetGraphicsCommandList()->ResourceBarrier(barriers.size(), barriers.data());
	}
	// VS
	{
		for (size_t i = 0; i < m_SRVsVS.size(); i++)
		{
			BindingSRV& srv = m_SRVsVS[i];
			D3D12_CPU_DESCRIPTOR_HANDLE descriptorHeapHandle = d3d12RHI->GetCPUDescriptorHandle(m_descriptorBlockIndex, srv.m_slotIndex);
			d3d12RHI->GetDevice()->CreateShaderResourceView(((D3D12Texture*)srv.m_resource)->m_underlyingResource, &srv.m_SRVDesc, descriptorHeapHandle);
		}
		for (size_t i = 0; i < m_UAVsVS.size(); i++)
		{
			BindingUAV& uav = m_UAVsVS[i];
			D3D12_CPU_DESCRIPTOR_HANDLE descriptorHeapHandle = d3d12RHI->GetCPUDescriptorHandle(m_descriptorBlockIndex, uav.m_slotIndex);
			d3d12RHI->GetDevice()->CreateUnorderedAccessView(((D3D12Texture*)uav.m_resource)->m_underlyingResource, nullptr, &uav.m_UAVDesc, descriptorHeapHandle);
		}
	}
	// PS
	{
		for (size_t i = 0; i < m_SRVsPS.size(); i++)
		{
			BindingSRV& srv = m_SRVsPS[i];
			D3D12_CPU_DESCRIPTOR_HANDLE descriptorHeapHandle = d3d12RHI->GetCPUDescriptorHandle(m_descriptorBlockIndex, srv.m_slotIndex);
			d3d12RHI->GetDevice()->CreateShaderResourceView(((D3D12Texture*)srv.m_resource)->m_underlyingResource, &srv.m_SRVDesc, descriptorHeapHandle);
		}
		for (size_t i = 0; i < m_UAVsPS.size(); i++)
		{
			BindingUAV& uav = m_UAVsPS[i];
			D3D12_CPU_DESCRIPTOR_HANDLE descriptorHeapHandle = d3d12RHI->GetCPUDescriptorHandle(m_descriptorBlockIndex, uav.m_slotIndex);
			d3d12RHI->GetDevice()->CreateUnorderedAccessView(((D3D12Texture*)uav.m_resource)->m_underlyingResource, nullptr, &uav.m_UAVDesc, descriptorHeapHandle);
		}
	}
	// All
	{
		for (size_t i = 0; i < m_SRVsAll.size(); i++)
		{
			BindingSRV& srv = m_SRVsAll[i];
			D3D12_CPU_DESCRIPTOR_HANDLE descriptorHeapHandle = d3d12RHI->GetCPUDescriptorHandle(m_descriptorBlockIndex, srv.m_slotIndex);
			d3d12RHI->GetDevice()->CreateShaderResourceView(((D3D12Texture*)srv.m_resource)->m_underlyingResource, &srv.m_SRVDesc, descriptorHeapHandle);
		}
		for (size_t i = 0; i < m_UAVsAll.size(); i++)
		{
			BindingUAV& uav = m_UAVsAll[i];
			D3D12_CPU_DESCRIPTOR_HANDLE descriptorHeapHandle = d3d12RHI->GetCPUDescriptorHandle(m_descriptorBlockIndex, uav.m_slotIndex);
			d3d12RHI->GetDevice()->CreateUnorderedAccessView(((D3D12Texture*)uav.m_resource)->m_underlyingResource, nullptr, &uav.m_UAVDesc, descriptorHeapHandle);
		}
	}

}

NAMESPACE_XYH_END

