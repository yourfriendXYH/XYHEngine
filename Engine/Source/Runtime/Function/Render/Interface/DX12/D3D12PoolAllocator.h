#pragma once
#include <Common.h>
#include <d3d12.h>
#include <Runtime/Function/Render/Interface/RHIPoolAllocator.h>
#include "D3D12Access.h"
#include "D3D12Resources.h"

NAMESPACE_XYH_BEGIN

enum class EResourceAllocationStrategy
{
	// 此策略使用已放置资源，从底层 ID3D12Heap 中子分配缓冲区。
	// 这样做的好处是，每个缓冲区都可以拥有自己的资源状态，并且可以像其他任何缓冲区一样使用。
	// 此策略的缺点是 API 限制，该限制将最小缓冲区大小强制为 64KB，从而导致分配器内部碎片较大。
	kPlacedResource,
	// 另一种做法是从单个大缓冲区中手动进行子分配，从而可将块分配粒度降至 1 字节。不过，这种策略仅真正适用于创建后会被视为只读的缓冲区（即大多数索引缓冲区和顶点缓冲区）。
	// 这是因为底层资源一次只能处于一种状态。
	kManualSubAllocation
};

struct D3D12ResourceInitConfig
{
	static D3D12ResourceInitConfig CreateUpload()
	{
		D3D12ResourceInitConfig Config;
		Config.heapType = D3D12_HEAP_TYPE_UPLOAD;
		Config.heapFlags = D3D12_HEAP_FLAG_ALLOW_ONLY_BUFFERS;
		Config.resourceFlags = D3D12_RESOURCE_FLAG_NONE;
		Config.initialD3D12Access = ED3D12Access::GenericRead;
		return Config;
	}

	bool operator==(const D3D12ResourceInitConfig& inOther) const
	{
		return heapType == inOther.heapType &&
			heapFlags == inOther.heapFlags &&
			resourceFlags == inOther.resourceFlags &&
			initialD3D12Access == inOther.initialD3D12Access;
	}

	D3D12_HEAP_TYPE heapType;
	D3D12_HEAP_FLAGS heapFlags;

	D3D12_RESOURCE_FLAGS resourceFlags;

	ED3D12Access initialD3D12Access;
};

class D3D12PoolAllocator
{
public:
	D3D12PoolAllocator(
		D3D12Device* ParentDevice, 
		RHIGPUMask VisibleNodes, 
		const D3D12ResourceInitConfig& InInitConfig,
		const std::string& InName,
		EResourceAllocationStrategy InAllocationStrategy, 
		uint64_t InDefaultPoolSize, 
		uint32_t InPoolAlignment, 
		uint32_t InMaxAllocationSize, 
		RHIMemoryPool::EFreeListOrder InFreeListOrder, 
		bool bInDefragEnabled, 
		HeapId InTraceParentHeapId, 
		ERHIPoolAllocationStrategy InPoolAllocationStrategy, 
		uint16_t InOverFlowPoolsCount);
	~D3D12PoolAllocator();

	void TransferOwnership(D3D12ResourceLocation& InSource, D3D12ResourceLocation& InDest);
};

NAMESPACE_XYH_END