#pragma once
#include <Common.h>
#include <array>
#include <Runtime/Function/Render/Interface/RHIPipeline.h>
#include <Runtime/Function/Render/Interface/RHIContext.h>
#include <Runtime/Function/Render/Interface/RHIResources.h>
#include "D3D12Queue.h"
#include "D3D12RHICommon.h"
#include "D3D12ConstantBuffer.h"

NAMESPACE_XYH_BEGIN

class D3D12Device;
//class D3D12ConstantBuffer;

class D3D12ContextCommon
{
protected:
	D3D12ContextCommon(D3D12Device* device, ED3D12QueueType queueType, bool bIsDefaultContext);

public:
	virtual ~D3D12ContextCommon() = default;

public:

	D3D12Device* const m_device;

	ED3D12QueueType const m_queueType;

	bool const m_bIsDefaultContext;
};

class D3D12CommandContextBase : public IRHIComputeContext, public D3D12AdapterChild
{
public:
	D3D12CommandContextBase(D3D12Adapter* inParentAdapter/*, FRHIGPUMask InGPUMask*/);

	static D3D12CommandContextBase* Get(IRHIComputeContext* RHIContext)
	{
		return RHIContext ? static_cast<D3D12CommandContextBase*>(&RHIContext->GetLowestLevelContext()) : nullptr;
	}
};

class D3D12CommandContext : public D3D12ContextCommon, public D3D12CommandContextBase, public D3D12DeviceChild
{
public:
	D3D12CommandContext(class D3D12Device* inParentDevice, ED3D12QueueType queueType, bool bIsDefaultContext);
	virtual ~D3D12CommandContext();

public:

	std::array<D3D12ConstantBuffer, 1u> m_stageConstantBuffers;

};

class D3D12ContextArray : public TRHIPipelineArray<D3D12CommandContextBase*>
{
public:
	// set
	D3D12ContextArray(RHIContextArray const& contexts)
	{
		for (int32_t index = 0; index < int32_t(ERHIPipelineType::Num); ++index)
		{
			(*this)[index] = D3D12CommandContextBase::Get(contexts[index]);
		}
	}

	// get
	operator RHIContextArray() const
	{
		RHIContextArray result;
		for (int32_t index = 0; index < int32_t(ERHIPipelineType::Num); ++index)
		{
			D3D12CommandContextBase* base = (*this)[index];
			result[index] = base ? &base->GetHighestLevelContext() : nullptr;
		}
		return result;
	}
};

NAMESPACE_XYH_END