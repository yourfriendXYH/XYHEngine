#include "BasePass.h"
#include <Runtime/Function/Render/RenderPass.h>
#include <Runtime/Function/Render/Interface/DX12/D3D12RHI.h>
#include <Runtime/Function/Render/Interface/DX12/D3D12Util.h>
NAMESPACE_XYH_BEGIN

static RenderPass* sBasePass = nullptr;

static D3D12_VERTEX_BUFFER_VIEW sVBOView[2];
static D3D12_INDEX_BUFFER_VIEW sIBOView;

void InitBasePass(
	std::shared_ptr<RHI> inRHI, 
	RHIBuffer* inGlobalConstantsBuffer, RHIBuffer* inPositionBuffer, RHIBuffer* inAttributeBuffer, RHIBuffer* inIndexBuffer, 
	RHITexture* inColorRT, RHITexture* inDSRT, 
	RHITexture* inGBufferA, RHITexture* inGBufferB, RHITexture* inGBufferC)
{
    sVBOView[0] = {};
    sVBOView[0].BufferLocation = ((D3D12Buffer*)inPositionBuffer)->m_resource->GetGPUVirtualAddress();
    sVBOView[0].StrideInBytes = sizeof(float) * 3;
    sVBOView[0].SizeInBytes = sizeof(float) * 3 * 54;
    sVBOView[1] = {};
    sVBOView[1].BufferLocation = ((D3D12Buffer*)inAttributeBuffer)->m_resource->GetGPUVirtualAddress();
    sVBOView[1].StrideInBytes = sizeof(unsigned char) * 8;
    sVBOView[1].SizeInBytes = sizeof(unsigned char) * 8 * 54;

    sIBOView = {};
    sIBOView.BufferLocation = ((D3D12Buffer*)inIndexBuffer)->m_resource->GetGPUVirtualAddress();
    sIBOView.Format = DXGI_FORMAT_R16_UINT;
    sIBOView.SizeInBytes = ((D3D12Buffer*)inIndexBuffer)->m_resource->GetDesc().Width;

    RenderPass* renderPass = new RenderPass(inRHI, ERenderPassType::ERPT_GRAPHICS, "BasePass");
    renderPass->AddConstantBuffer(0, inGlobalConstantsBuffer, D3D12_SHADER_VISIBILITY_VERTEX, true);
    renderPass->SetDSRT(inDSRT);

    renderPass->SetColorRTCount(4);
    renderPass->SetColorRT(
        0,
        inColorRT,{
        FALSE, FALSE,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_LOGIC_OP_NOOP,
        D3D12_COLOR_WRITE_ENABLE_ALL}
    );
    renderPass->SetColorRT(
        1,
        inGBufferA, {
        FALSE, FALSE,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_LOGIC_OP_NOOP,
        D3D12_COLOR_WRITE_ENABLE_ALL }
        );
    renderPass->SetColorRT(
        2,
        inGBufferB, {
        FALSE, FALSE,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_LOGIC_OP_NOOP,
        D3D12_COLOR_WRITE_ENABLE_ALL }
        );
    renderPass->SetColorRT(
        3,
        inGBufferC, {
        FALSE, FALSE,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_LOGIC_OP_NOOP,
        D3D12_COLOR_WRITE_ENABLE_ALL }
        );

    renderPass->InitRootSignature();
    sBasePass = renderPass;

    D3D12RHI* d3d12RHI = dynamic_cast<D3D12RHI*>(inRHI.get());

    D3D12ShaderData vsShader = d3d12RHI->CreateShaderFromFileSM6(L"Engine/Shader/hlsl/BasePass.hlsl", L"MainVS", L"vs_6_0");
    D3D12ShaderData psShader = d3d12RHI->CreateShaderFromFileSM6(L"Engine/Shader/hlsl/BasePass.hlsl", L"MainPS", L"ps_6_0");

    D3D12_INPUT_ELEMENT_DESC vertexDataElementDesc[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TANGENTX", 0, DXGI_FORMAT_R8G8B8A8_SNORM, 1, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TANGENTZ", 0, DXGI_FORMAT_R8G8B8A8_SNORM, 1, 4, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
    };

    D3D12_INPUT_LAYOUT_DESC vertexDataLayoutDesc = {};
    vertexDataLayoutDesc.NumElements = _countof(vertexDataElementDesc);
    vertexDataLayoutDesc.pInputElementDescs = vertexDataElementDesc;

    D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc = {};
    psoDesc.pRootSignature = sBasePass->m_rootSignature;
    psoDesc.VS = vsShader.GetShaderBytecode();
    psoDesc.PS = psShader.GetShaderBytecode();
    for (size_t i = 0; i < sBasePass->m_RTs.size(); i++)
    {
        psoDesc.RTVFormats[i] = ((D3D12Texture*)sBasePass->m_RTs[i])->m_RTVFormat;
    }
    psoDesc.DSVFormat = ((D3D12Texture*)inDSRT)->m_RTVFormat;
    psoDesc.SampleDesc.Count = 1;
    psoDesc.SampleDesc.Quality = 0;
    psoDesc.SampleMask = 0xffffffff;
    psoDesc.InputLayout = vertexDataLayoutDesc;
    psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

    psoDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    psoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    psoDesc.RasterizerState.DepthClipEnable = true;
    psoDesc.RasterizerState.FrontCounterClockwise = true;

    psoDesc.DepthStencilState.DepthEnable = TRUE;   // 开启深度测试
    psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO; // 不写深度，直接用PreZ比较
    psoDesc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;

    // 抄的虚幻
    psoDesc.DepthStencilState.StencilEnable = true;
    psoDesc.DepthStencilState.StencilReadMask = 0xFF;
    psoDesc.DepthStencilState.StencilWriteMask = 0xF4;
    psoDesc.DepthStencilState.FrontFace = { D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_REPLACE,D3D12_COMPARISON_FUNC_ALWAYS };
    psoDesc.DepthStencilState.BackFace = { D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_REPLACE,D3D12_COMPARISON_FUNC_ALWAYS };

    psoDesc.BlendState = { 0 };
    psoDesc.BlendState.IndependentBlendEnable = true;
    for (int i = 0; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
    {
        if (i < sBasePass->m_RTBlendDescs.size())
        {
            psoDesc.BlendState.RenderTarget[i] = sBasePass->m_RTBlendDescs[i];
        }
        else
        {
            psoDesc.BlendState.RenderTarget[i] = sBasePass->m_RT0BlendDesc;
        }
    }
    psoDesc.NumRenderTargets = sBasePass->m_RTs.size();
    HRESULT hResult = d3d12RHI->GetDevice()->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&sBasePass->m_PSO));
    if (FAILED(hResult))
    {
        printf("CreateGraphicsPipelineState failed: 0x%08x\n", hResult);
    }

    sBasePass->m_viewport = { inRHI->m_viewport.m_x, inRHI->m_viewport.m_y, inRHI->m_viewport.m_width, inRHI->m_viewport.m_height, 0.0f, 1.0f };
    sBasePass->m_scissor = { inRHI->m_scissor.m_offset.m_x, inRHI->m_scissor.m_offset.m_y, (long)inRHI->m_scissor.m_extent.m_width, (long)inRHI->m_scissor.m_extent.m_height };
}

void ExecuteBasePass(std::shared_ptr<RHI> inRHI)
{
    D3D12RHI* d3d12RHI = dynamic_cast<D3D12RHI*>(inRHI.get());

    sBasePass->PreExecute();

    std::vector<D3D12_RESOURCE_BARRIER> barriers;
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sBasePass->m_RTs[0])->m_underlyingResource, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_STATE_RENDER_TARGET));
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sBasePass->m_RTs[1])->m_underlyingResource, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_STATE_RENDER_TARGET));
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sBasePass->m_RTs[2])->m_underlyingResource, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_STATE_RENDER_TARGET));
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sBasePass->m_RTs[3])->m_underlyingResource, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_STATE_RENDER_TARGET));
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sBasePass->m_DSRT)->m_underlyingResource, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_STATE_DEPTH_WRITE));
    d3d12RHI->GetGraphicsCommandList()->ResourceBarrier(barriers.size(), barriers.data());
    barriers.clear();

    D3D12_CPU_DESCRIPTOR_HANDLE cpuDescriptorHandleDSRT = sBasePass->m_DSVDescriptorHeap->GetCPUDescriptorHandleForHeapStart();
    d3d12RHI->GetGraphicsCommandList()->OMSetRenderTargets(sBasePass->m_RTHandles.size(), sBasePass->m_RTHandles.data(), FALSE, &cpuDescriptorHandleDSRT);
    float clearColor[] = { 0.0f, 0.0f, 0.0f, 1.0f };
    //清理RenderTarget
    d3d12RHI->GetGraphicsCommandList()->ClearRenderTargetView(sBasePass->m_RTHandles[0], clearColor, 0, nullptr); //有物体的像素Alpha值为0
    clearColor[3] = 0.0f;
    d3d12RHI->GetGraphicsCommandList()->ClearRenderTargetView(sBasePass->m_RTHandles[1], clearColor, 0, nullptr);
    d3d12RHI->GetGraphicsCommandList()->ClearRenderTargetView(sBasePass->m_RTHandles[2], clearColor, 0, nullptr);
    d3d12RHI->GetGraphicsCommandList()->ClearRenderTargetView(sBasePass->m_RTHandles[3], clearColor, 0, nullptr);

    d3d12RHI->GetGraphicsCommandList()->SetGraphicsRootSignature(sBasePass->m_rootSignature);
    d3d12RHI->GetGraphicsCommandList()->SetPipelineState(sBasePass->m_PSO);
    d3d12RHI->GetGraphicsCommandList()->RSSetViewports(1, &sBasePass->m_viewport);
    d3d12RHI->GetGraphicsCommandList()->RSSetScissorRects(1, &sBasePass->m_scissor);

    for (size_t i = 0; i < sBasePass->m_rootConstantBuffers.size(); i++)
    {
        BindingCB& cb = sBasePass->m_rootConstantBuffers[i];
        d3d12RHI->GetGraphicsCommandList()->SetGraphicsRootConstantBufferView(i, ((D3D12Buffer*)cb.m_resource)->m_resource->GetGPUVirtualAddress());
    }

    const float blendFactor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    d3d12RHI->GetGraphicsCommandList()->OMSetBlendFactor(blendFactor);
    d3d12RHI->GetGraphicsCommandList()->OMSetStencilRef(0x84);

    d3d12RHI->GetGraphicsCommandList()->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    d3d12RHI->GetGraphicsCommandList()->IASetVertexBuffers(0, 2, sVBOView);
    d3d12RHI->GetGraphicsCommandList()->IASetIndexBuffer(&sIBOView);

    //6 x 4 x 2 x 3 => 48 x 3 = 144
    d3d12RHI->GetGraphicsCommandList()->DrawIndexedInstanced(144, 2, 0, 0, 0);

    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sBasePass->m_RTs[0])->m_underlyingResource, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_GENERIC_READ));
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sBasePass->m_RTs[1])->m_underlyingResource, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_GENERIC_READ));
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sBasePass->m_RTs[2])->m_underlyingResource, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_GENERIC_READ));
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sBasePass->m_RTs[3])->m_underlyingResource, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_GENERIC_READ));
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sBasePass->m_DSRT)->m_underlyingResource, D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_GENERIC_READ));
    d3d12RHI->GetGraphicsCommandList()->ResourceBarrier(barriers.size(), barriers.data());
}


NAMESPACE_XYH_END

