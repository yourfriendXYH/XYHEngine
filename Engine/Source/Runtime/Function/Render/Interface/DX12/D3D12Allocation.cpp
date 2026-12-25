#include "D3D12Allocation.h"
#include "D3D12Device.h"
#include "D3D12Adapter.h"
#include <Runtime/Core/Math/Math.h>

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

bool D3D12BuddyAllocator::TryAllocate(uint32_t sizeInBytes, uint32_t alignment, D3D12ResourceLocation& resourceLocation)
{
	// 多线程
	//FScopeLock Lock(&CS);
	
	if (CanAllocate(sizeInBytes, alignment))
	{
		Allocate(sizeInBytes, alignment, resourceLocation);
		return true;
	}
	else
	{
		INCREASE_ALLOC_COUNTER(FailedAllocationSpace, SizeInBytes);
		return false;
	}
}

void D3D12BuddyAllocator::Deallocate(D3D12ResourceLocation& resourceLocation)
{
	assert(IsOwner(resourceLocation));

	// 多线程
	//FScopeLock Lock(&CS);

	ID3D12Fence* fence;
	D3D12Adapter* adapter = GetParentDevice()->GetParentAdapter();
	D3D12ManualFence& frameFence = adapter->GetFrameFence();

	RetiredBlock& block = m_deferredDeletionQueue.emplace_back();
	block.frameFence = frameFence.GetNextFenceToSignal();

	D3D12BuddyAllocatorPrivateData& privateData = resourceLocation.GetBuddyAllocatorPrivateData();
	block.data.order = privateData.order;
	block.data.offset = privateData.offset;
	block.allocationSize = resourceLocation.GetSize();

	// 更新垃圾回收期间最后使用的帧围栏（frame fence）。
	m_lastUsedFrameFence = std::max(m_lastUsedFrameFence, block.frameFence);

	if (resourceLocation.GetResource()->IsPlacedResource())
	{
		block.placedResource = resourceLocation.GetResource();
	}

	INCREASE_ALLOC_COUNTER(NumBlocksInDeferredDeletionQueue, 1);

//	// 跟踪该分配
//#if !PLATFORM_WINDOWS
//	// 注意：在 Windows 上禁用此 LLM 钩子，是因为 LLM 跟踪 d3d12 缓冲区的方式中存在一个变通方案。
//	// LLM 在 UpdateBufferStats 函数中跟踪缓冲区数据，因为这是确保每当缓冲区被创建或释放时
//	// 都能更新 LLM 的最简单位置。但不幸的是，有些缓冲区会从这个分配器分配，
//	// 这意味着内存会被重复计算。因此，必须在此处禁用跟踪。
//	// 这确实意味着通过此分配器的非缓冲区内存将不会被跟踪，所以这需要一个更好的解决方案。
//	// 更详细的解释请参见 UpdateBufferStats。
//	LLM_IF_ENABLED(FLowLevelMemTracker::Get().OnLowLevelFree(ELLMTracker::Default, ResourceLocation.GetAddressForLLMTracking()));
//	{
//		const uint32 AllocSize = uint32(OrderToUnitSize(Block.Data.Order) * MinBlockSize);
//		LLM_SCOPED_PAUSE_TRACKING_WITH_ENUM_AND_AMOUNT_BYTAG(D3D12AllocatorUnused, int64(AllocSize), ELLMTracker::Default, ELLMAllocType::System);
//	}
//#endif
}

void D3D12BuddyAllocator::Initialize()
{
	D3D12Device* device = GetParentDevice();
	D3D12Adapter* adapter = device->GetParentAdapter();
}

void D3D12BuddyAllocator::Destroy()
{
}

void D3D12BuddyAllocator::CleanUpAllocations()
{
}

//void D3D12BuddyAllocator::DumpAllocatorStats(OutputDevice ar)
//{
//}

void D3D12BuddyAllocator::UpdateMemoryStats(uint32_t& IOMemoryAllocated, uint32_t& IOMemoryUsed, uint32_t& IOMemoryFree, uint32_t& IOAlignmentWaste, uint32_t& IOAllocatedPageCount, uint32_t& IOFullPageCount)
{
}

void D3D12BuddyAllocator::ReleaseAllResources()
{
}

uint32_t D3D12BuddyAllocator::AllocateBlock(uint32_t order)
{
	return 0;
}

void D3D12BuddyAllocator::DeallocateBlock(uint32_t offset, uint32_t order)
{
}

bool D3D12BuddyAllocator::CanAllocate(uint32_t size, uint32_t alignment)
{
	return false;
}

void D3D12BuddyAllocator::DeallocateInternal(RetiredBlock& Block)
{
}

void D3D12BuddyAllocator::Allocate(uint32_t SizeInBytes, uint32_t Alignment, D3D12ResourceLocation& ResourceLocation)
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

