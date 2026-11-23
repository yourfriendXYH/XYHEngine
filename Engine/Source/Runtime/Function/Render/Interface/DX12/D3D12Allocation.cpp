#include "D3D12Allocation.h"
#include "D3D12Device.h"

NAMESPACE_XYH_BEGIN


D3D12ResourceAllocator::D3D12ResourceAllocator(
	D3D12Device* parentDevice, 
	RHIGPUMask visibleNodes, 
	const D3D12ResourceInitConfig& inInitConfig, 
	const std::string& name, 
	uint32_t maxSizeForPooling)
	: D3D12DeviceChild(parentDevice)
	, D3D12MultiNodeGPUObject(parentDevice->GetGPUMask(), visibleNodes)
	, m_initConfig(inInitConfig)
	, m_debugName(name)
	, m_initialized(false)
	, m_maximumAllocationSizeForPooling(maxSizeForPooling)
{
}

D3D12ResourceAllocator::~D3D12ResourceAllocator()
{
}


D3D12BuddyAllocator::D3D12BuddyAllocator(
	D3D12Device* parentDevice,
	RHIGPUMask visibleNodes,
	const D3D12ResourceInitConfig& inInitConfig,
	const std::string& name,
	EResourceAllocationStrategy inAllocationStrategy,
	uint32_t maxSizeForPooling,
	uint32_t inMaxBlockSize,
	uint32_t inMinBlockSize,
	HeapId inTraceParentHeapId)
	: D3D12ResourceAllocator(parentDevice, visibleNodes, inInitConfig, name, maxSizeForPooling)
	, m_maxBlockSize(inMaxBlockSize)
	, m_minBlockSize(inMinBlockSize)
	, m_allocationStrategy(inAllocationStrategy)
	, m_backingHeap(nullptr)
{
}

ED3D12Access D3D12DefaultBufferAllocator::GetDefaultInitialD3D12Access(D3D12_HEAP_TYPE InHeapType, EBufferUsageFlags InBufferFlags, ED3D12ResourceStateMode InResourceStateMode)
{
	// Validate the create state
	if (InHeapType == D3D12_HEAP_TYPE_READBACK)
	{
		return ED3D12Access::CopyDest;
	}
	else if (InHeapType == D3D12_HEAP_TYPE_UPLOAD)
	{
		return ED3D12Access::GenericRead;
	}
	else if (InBufferFlags == EBufferUsageFlags::UnorderedAccess && InResourceStateMode == ED3D12ResourceStateMode::SingleState)
	{
		return ED3D12Access::UAVMask;
	}
//#if D3D12_RHI_RAYTRACING
//	else if (EnumHasAnyFlags(InBufferFlags, BUF_AccelerationStructure))
//	{
//		check(InHeapType == D3D12_HEAP_TYPE_DEFAULT);
//		return ED3D12Access::BVHRead | ED3D12Access::BVHWrite;
//	}
//#endif // D3D12_RHI_RAYTRACING
	else
	{
		return ED3D12Access::GenericRead;
	}
}

NAMESPACE_XYH_END

