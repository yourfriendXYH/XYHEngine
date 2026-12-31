#pragma once
#include <Common.h>
#include <Runtime/Function/Render/Interface/RHI.h>

NAMESPACE_XYH_BEGIN

void InitDirectionalLightingPass(
    std::shared_ptr<RHI> inRHI,
    RHIBuffer* inGlobalConstantsBuffer,
    RHITexture* inColorRT, RHITexture* inDSRT,
    RHITexture* inGBufferA, RHITexture* inGBufferB, RHITexture* inGBufferC
);

void ExecuteDirectionalLightingPass(std::shared_ptr<RHI> inRHI);

NAMESPACE_XYH_END