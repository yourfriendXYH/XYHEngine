#include "BasePass.h"
#include <Runtime/Function/Render/RenderPass.h>
#include <Runtime/Function/Render/Interface/DX12/D3D12RHI.h>
#include <Runtime/Function/Render/Interface/DX12/D3D12Util.h>
NAMESPACE_XYH_BEGIN

static RenderPass* sDirectionalLightingPass = nullptr;

static D3D12_VERTEX_BUFFER_VIEW sVBOView;

void InitDirectionalLightingPass(
    std::shared_ptr<RHI> inRHI,
    RHIBuffer* inGlobalConstantsBuffer,
    RHITexture* inColorRT, RHITexture* inDSRT,
    RHITexture* inGBufferA, RHITexture* inGBufferB, RHITexture* inGBufferC)
{

    D3D12RHI* d3d12RHI = dynamic_cast<D3D12RHI*>(inRHI.get());

    float fsqVertices[] = {
        1.0f,-1.0f,1.0f,1.0f,
        -3.0f,-1.0f,-1.0f,1.0f,
        1.0f,3.0f,1.0f,-1.0f
    };

    const RHIBufferCreateDesc desc = RHIBufferCreateDesc::CreateNull("").AddUsage(EBufferUsageFlags::VertexBuffer).SetSize(sizeof(fsqVertices)).DetermineInitialState();
    ST_RHIBufferInitializer bufferInit = inRHI->RHICreateBufferInitializer(desc);
    d3d12RHI->UploadDataToGPUBuffer(bufferInit.buffer, (unsigned char*)fsqVertices, sizeof(fsqVertices));

    sVBOView = {};
    sVBOView.BufferLocation = ((D3D12Buffer*)bufferInit.buffer)->m_resource->GetGPUVirtualAddress();
    sVBOView.StrideInBytes = sizeof(float) * 4;
    sVBOView.SizeInBytes = sizeof(float) * 4 * 3;

    RenderPass* renderPass = new RenderPass(inRHI, ERenderPassType::ERPT_GRAPHICS, "DirectionalLightingPass");
    renderPass->AddConstantBuffer(0, inGlobalConstantsBuffer, D3D12_SHADER_VISIBILITY_ALL, true);
    renderPass->SetSRV2DResource(0, 0, inGBufferA, ((D3D12Texture*)inGBufferA)->m_SRVFormat, D3D12_SHADER_VISIBILITY_PIXEL);
    renderPass->SetSRV2DResource(1, 1, inGBufferB, ((D3D12Texture*)inGBufferB)->m_SRVFormat, D3D12_SHADER_VISIBILITY_PIXEL);
    renderPass->SetSRV2DResource(2, 2, inGBufferC, ((D3D12Texture*)inGBufferC)->m_SRVFormat, D3D12_SHADER_VISIBILITY_PIXEL);
    renderPass->SetSRV2DResource(3, 3, inDSRT, ((D3D12Texture*)inDSRT)->m_SRVFormat, D3D12_SHADER_VISIBILITY_PIXEL);
    renderPass->SetDSRT(inDSRT);

    renderPass->SetColorRTCount(1);
    renderPass->SetColorRT(
        0,
        inColorRT, {
        TRUE, FALSE,
        D3D12_BLEND_ONE, D3D12_BLEND_ONE, D3D12_BLEND_OP_ADD,
        D3D12_BLEND_ONE, D3D12_BLEND_ONE, D3D12_BLEND_OP_ADD,
        D3D12_LOGIC_OP_NOOP,
        D3D12_COLOR_WRITE_ENABLE_ALL }
        );

    renderPass->InitRootSignature();
    sDirectionalLightingPass = renderPass;


    D3D12ShaderData vsShader = d3d12RHI->CreateShaderFromFileSM6(L"Engine/Shader/hlsl/DirectionalLightingPass.hlsl", L"MainVS", L"vs_6_0");
    D3D12ShaderData psShader = d3d12RHI->CreateShaderFromFileSM6(L"Engine/Shader/hlsl/DirectionalLightingPass.hlsl", L"MainPS", L"ps_6_0");

    D3D12_INPUT_ELEMENT_DESC vertexDataElementDesc[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
    };

    D3D12_INPUT_LAYOUT_DESC vertexDataLayoutDesc = {};
    vertexDataLayoutDesc.NumElements = _countof(vertexDataElementDesc);
    vertexDataLayoutDesc.pInputElementDescs = vertexDataElementDesc;

    D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc = {};
    psoDesc.pRootSignature = sDirectionalLightingPass->m_rootSignature;
    psoDesc.VS = vsShader.GetShaderBytecode();
    psoDesc.PS = psShader.GetShaderBytecode();
    for (size_t i = 0; i < sDirectionalLightingPass->m_RTs.size(); i++)
    {
        psoDesc.RTVFormats[i] = ((D3D12Texture*)sDirectionalLightingPass->m_RTs[i])->m_RTVFormat;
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

    psoDesc.DepthStencilState.DepthEnable = FALSE;   // 关闭深度测试
    psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO; // 不写深度，直接用PreZ比较
    psoDesc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
    // 抄的虚幻
    psoDesc.DepthStencilState.StencilEnable = false;
    psoDesc.DepthStencilState.StencilReadMask = 0xFF;
    psoDesc.DepthStencilState.StencilWriteMask = 0xF4;
    psoDesc.DepthStencilState.FrontFace = { D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_REPLACE,D3D12_COMPARISON_FUNC_ALWAYS };
    psoDesc.DepthStencilState.BackFace = { D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_REPLACE,D3D12_COMPARISON_FUNC_ALWAYS };

    psoDesc.BlendState = { 0 };
    psoDesc.BlendState.IndependentBlendEnable = true;
    for (int i = 0; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
    {
        if (i < sDirectionalLightingPass->m_RTBlendDescs.size())
        {
            psoDesc.BlendState.RenderTarget[i] = sDirectionalLightingPass->m_RTBlendDescs[i];
        }
        else
        {
            psoDesc.BlendState.RenderTarget[i] = sDirectionalLightingPass->m_RT0BlendDesc;
        }
    }
    psoDesc.NumRenderTargets = sDirectionalLightingPass->m_RTs.size();
    HRESULT hResult = d3d12RHI->GetDevice()->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&sDirectionalLightingPass->m_PSO));
    if (FAILED(hResult))
    {
        printf("CreateGraphicsPipelineState failed: 0x%08x\n", hResult);
    }

    sDirectionalLightingPass->m_viewport = { inRHI->m_viewport.m_x, inRHI->m_viewport.m_y, inRHI->m_viewport.m_width, inRHI->m_viewport.m_height, 0.0f, 1.0f };
    sDirectionalLightingPass->m_scissor = { inRHI->m_scissor.m_offset.m_x, inRHI->m_scissor.m_offset.m_y, (long)inRHI->m_scissor.m_extent.m_width, (long)inRHI->m_scissor.m_extent.m_height };
}

void ExecuteDirectionalLightingPass(std::shared_ptr<RHI> inRHI)
{
    D3D12RHI* d3d12RHI = dynamic_cast<D3D12RHI*>(inRHI.get());

    sDirectionalLightingPass->PreExecute();

    std::vector<D3D12_RESOURCE_BARRIER> barriers;
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sDirectionalLightingPass->m_RTs[0])->m_underlyingResource, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_STATE_RENDER_TARGET));
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sDirectionalLightingPass->m_DSRT)->m_underlyingResource, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_STATE_DEPTH_WRITE));
    d3d12RHI->GetGraphicsCommandList()->ResourceBarrier(barriers.size(), barriers.data());
    barriers.clear();

    D3D12_CPU_DESCRIPTOR_HANDLE cpuDescriptorHandleDSRT = sDirectionalLightingPass->m_DSVDescriptorHeap->GetCPUDescriptorHandleForHeapStart();
    d3d12RHI->GetGraphicsCommandList()->OMSetRenderTargets(sDirectionalLightingPass->m_RTHandles.size(), sDirectionalLightingPass->m_RTHandles.data(), FALSE, &cpuDescriptorHandleDSRT);

    d3d12RHI->GetGraphicsCommandList()->SetGraphicsRootSignature(sDirectionalLightingPass->m_rootSignature);
    d3d12RHI->GetGraphicsCommandList()->SetPipelineState(sDirectionalLightingPass->m_PSO);
    d3d12RHI->GetGraphicsCommandList()->RSSetViewports(1, &sDirectionalLightingPass->m_viewport);
    d3d12RHI->GetGraphicsCommandList()->RSSetScissorRects(1, &sDirectionalLightingPass->m_scissor);

    for (size_t i = 0; i < sDirectionalLightingPass->m_rootConstantBuffers.size(); i++)
    {
        BindingCB& cb = sDirectionalLightingPass->m_rootConstantBuffers[i];
        d3d12RHI->GetGraphicsCommandList()->SetGraphicsRootConstantBufferView(i, ((D3D12Buffer*)cb.m_resource)->m_resource->GetGPUVirtualAddress());
    }

    const float blendFactor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    d3d12RHI->GetGraphicsCommandList()->OMSetBlendFactor(blendFactor);

    d3d12RHI->GetGraphicsCommandList()->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    d3d12RHI->GetGraphicsCommandList()->IASetVertexBuffers(0, 1, &sVBOView);

    //6 x 4 x 2 x 3 => 48 x 3 = 144
    d3d12RHI->GetGraphicsCommandList()->DrawInstanced(3, 1, 0, 0);

    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sDirectionalLightingPass->m_RTs[0])->m_underlyingResource, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_GENERIC_READ));
    barriers.push_back(D3D12Util::InitResourceBarrier(((D3D12Texture*)sDirectionalLightingPass->m_DSRT)->m_underlyingResource, D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_GENERIC_READ));
    d3d12RHI->GetGraphicsCommandList()->ResourceBarrier(barriers.size(), barriers.data());
}


NAMESPACE_XYH_END

