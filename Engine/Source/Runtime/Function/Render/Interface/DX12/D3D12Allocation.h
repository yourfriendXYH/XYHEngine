#pragma once
#include <Common.h>
#include <set>
#include "D3D12Access.h"
#include <Runtime/Function/Render/Interface/RHIDefinitions.h>
#include "D3D12Resources.h"
#include "D3D12PoolAllocator.h"
#include "D3D12RHICommon.h"

NAMESPACE_XYH_BEGIN

class D3D12ResourceAllocator : public D3D12DeviceChild, public D3D12MultiNodeGPUObject
{
public:

	D3D12ResourceAllocator(
		D3D12Device* parentDevice,
		RHIGPUMask visibleNodes,
		const D3D12ResourceInitConfig& inInitConfig,
		const std::string& name,
		uint32_t maxSizeForPooling);
	~D3D12ResourceAllocator();

	const D3D12ResourceInitConfig& GetInitConfig() const { return m_initConfig; }
	const uint32_t GetMaximumAllocationSizeForPooling() const { return m_maximumAllocationSizeForPooling; }

protected:

	const D3D12ResourceInitConfig m_initConfig;
	const std::string m_debugName;
	bool m_initialized;

	// 凡是超过这个尺寸的分配,直接走“专线”(直接创建专属的heap/resource),不进池。
	// 这类大分配本身发生频率很低,所以(直接分配的)CPU开销可以忽略。
	const uint32_t m_maximumAllocationSizeForPooling;

	//FCriticalSection CS;	// 线程安全锁

#if defined(D3D12RHI_TRACK_DETAILED_STATS)
	uint32 SpaceAlignedUsed;
	uint32 SpaceActualUsed;
	uint32 NumBlocksInDeferredDeletionQueue;
	uint32 PeakUsage;
	uint32 FailedAllocationSpace;
#endif
};

// 使用伙伴分配方法，从一段固定范围的地址中分配内存块。
// 伙伴分配能够以相当快的速度分配任意大小的块，碎片很少，并且能高效地复用已释放的区间。
// 当某个块被释放时，如果它的邻居（伙伴）是相邻且空闲的，就会尝试将两者合并。
// 基于微软（MSFT）billkris 的参考实现。
// 不幸的是，API 把放置型 buffer 资源的最小尺寸限制为 64K。

#if defined(D3D12RHI_TRACK_DETAILED_STATS)
#define INCREASE_ALLOC_COUNTER(A, B) (A = A + B);
#define DECREASE_ALLOC_COUNTER(A, B) (A = A - B);
#else
#define INCREASE_ALLOC_COUNTER(A, B)
#define DECREASE_ALLOC_COUNTER(A, B)
#endif

class D3D12BuddyAllocator : public D3D12ResourceAllocator
{
public:
	D3D12BuddyAllocator(
		D3D12Device* parentDevice,
		RHIGPUMask visibleNodes,
		const D3D12ResourceInitConfig& inInitConfig,
		const std::string& name,
		EResourceAllocationStrategy inAllocationStrategy,
		uint32_t maxSizeForPooling,
		uint32_t inMaxBlockSize,
		uint32_t inMinBlockSize,
		HeapId inTraceParentHeapId);

	bool TryAllocate(uint32_t sizeInBytes, uint32_t alignment, D3D12ResourceLocation& resourceLocation);

	void Deallocate(D3D12ResourceLocation& resourceLocation);

	void Initialize();

	void Destroy();

	void CleanUpAllocations();

	void DumpAllocatorStats(class OutputDevice ar);

	void UpdateMemoryStats(uint32_t& IOMemoryAllocated, uint32_t& IOMemoryUsed, uint32_t& IOMemoryFree, uint32_t& IOAlignmentWaste, uint32_t& IOAllocatedPageCount, uint32_t& IOFullPageCount);

	void ReleaseAllResources();

	void Reset();

	inline bool IsEmpty()
	{
		return m_freeBlocks[m_maxOrder].size() == 1;
	}
	inline uint64_t GetLastUsedFrameFence() const { return m_lastUsedFrameFence; }

	inline uint32_t GetTotalSizeUsed() const { return m_totalSizeUsed; }

	inline uint64_t GetAllocationOffsetInBytes(const D3D12BuddyAllocatorPrivateData& allocatorPrivateData) const { return uint64_t(allocatorPrivateData.offset) * m_minBlockSize; }

	inline D3D12Heap* GetBackingHeap() { assert(m_allocationStrategy == EResourceAllocationStrategy::kPlacedResource); return m_backingHeap/*.GetReference()*/; }

	inline bool IsOwner(D3D12ResourceLocation& resourceLocation)
	{
		return resourceLocation.GetAllocator() == (D3D12BaseAllocatorType*)this;
	}

private:
	struct RetiredBlock
	{
		D3D12Resource* placedResource;
		uint64_t frameFence;
		D3D12BuddyAllocatorPrivateData data;
//#if defined(D3D12RHI_TRACK_DETAILED_STATS)
//		// Actual size only used for tracking memory stats
//		uint32 AllocationSize;
//#endif
	};

	inline uint32_t SizeToUnitSize(uint32_t size) const
	{
		return (size + (m_minBlockSize - 1)) / m_minBlockSize;
	}

	inline uint32_t UnitSizeToOrder(uint32_t size) const
	{
		unsigned long result;
		_BitScanReverse(&result, size + size - 1); // ceil(log2(size))
		return result;
	}

	inline uint32_t GetBuddyOffset(const uint32_t& offset, const uint32_t& size)
	{
		return offset ^ size;
	}

	uint32_t OrderToUnitSize(uint32_t order) const { return ((uint32_t)1) << order; }
	uint32_t AllocateBlock(uint32_t order);
	void DeallocateBlock(uint32_t offset, uint32_t order);

	bool CanAllocate(uint32_t size, uint32_t alignment);

	void DeallocateInternal(RetiredBlock& Block);

	void Allocate(uint32_t SizeInBytes, uint32_t Alignment, D3D12ResourceLocation& ResourceLocation);

protected:

	const uint32_t m_maxBlockSize;
	const uint32_t m_minBlockSize;
	const EResourceAllocationStrategy m_allocationStrategy;

	D3D12Resource* m_backingResource;
	D3D12Heap* m_backingHeap;

private:

	std::vector<std::set<uint32_t>> m_freeBlocks;
	uint32_t m_maxOrder;

	uint64_t m_lastUsedFrameFence;

	uint32_t m_totalSizeUsed;

	std::vector<RetiredBlock> m_deferredDeletionQueue;

	HeapId TraceHeapId;

	bool m_heapFullMessageDisplayed;
};

class D3D12DefaultBufferAllocator/* : public FD3D12DeviceChild, public FD3D12MultiNodeGPUObject*/
{
public:
	//FD3D12DefaultBufferAllocator(FD3D12Device* InParent, FRHIGPUMask VisibleNodes);

	//// Grab a buffer from the available buffers or create a new buffer if none are available
	//void AllocDefaultResource(
	//	D3D12_HEAP_TYPE InHeapType,
	//	const D3D12_RESOURCE_DESC& pDesc,
	//	EBufferUsageFlags InBufferUsage,
	//	ED3D12ResourceStateMode InResourceStateMode,
	//	ED3D12Access InCreateD3D12Access,
	//	FD3D12ResourceLocation& ResourceLocation,
	//	uint32 Alignment,
	//	const TCHAR* Name);

	//void FreeDefaultBufferPools();
	//void BeginFrame(FD3D12ContextArray const& Contexts);
	//void CleanupFreeBlocks(uint64 InFrameLag);
	//void UpdateMemoryStats();

	//static bool IsPlacedResource(D3D12_RESOURCE_FLAGS InResourceFlags, ED3D12ResourceStateMode InResourceStateMode, uint32 Alignment);
	static ED3D12Access GetDefaultInitialD3D12Access(D3D12_HEAP_TYPE InHeapType, EBufferUsageFlags InBufferFlags, ED3D12ResourceStateMode InResourceStateMode);

private:

	//FD3D12BufferPool* CreateBufferPool(D3D12_HEAP_TYPE InHeapType, D3D12_RESOURCE_FLAGS InResourceFlags, EBufferUsageFlags InBufferUsage, ED3D12ResourceStateMode InResourceStateMode, uint32 Alignment);

	//TArray<FD3D12BufferPool*> DefaultBufferPools;
	//FCriticalSection CS;
	//HeapId TraceHeapId;
};

NAMESPACE_XYH_END