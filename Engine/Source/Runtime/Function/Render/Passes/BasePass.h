#pragma once
#include <Common.h>
#include <Runtime/Function/Render/Interface/RHI.h>

NAMESPACE_XYH_BEGIN

void InitBasePass(
	std::shared_ptr<RHI> inRHI,
	RHIBuffer* inGlobalConstantsBuffer,
	RHIBuffer* inPositionBuffer,
	RHIBuffer* inAttributeBuffer,
	RHIBuffer* inIndexBuffer,
	RHITexture* inColorRT,
	RHITexture* inDSRT,
	RHITexture* inGBufferA,
	RHITexture* inGBufferB,
	RHITexture* inGBufferC
);

void ExecuteBasePass(std::shared_ptr<RHI> inRHI);

NAMESPACE_XYH_END