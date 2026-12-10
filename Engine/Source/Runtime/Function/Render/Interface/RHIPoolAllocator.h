#pragma once
#include <Common.h>
#include <cstdint>

NAMESPACE_XYH_BEGIN

class FRHIPoolResource
{
};

// 池所支持资源类型（可以是任意一种或全部）。
enum class ERHIPoolResourceTypes
{
	Buffers = 0x1,
	RTDSTextures = 0x2,
	NonRTDSTextures = 0x4,
	All = Buffers | RTDSTextures | NonRTDSTextures,
};

// 分配策略类型
enum class ERHIPoolAllocationStrategy
{
	Immediate,
	Async,
	Count
};

struct RHIPoolAllocationData
{
public:
	void Reset();
};

class RHIMemoryPool
{
public:
	enum class EFreeListOrder
	{
		SortBySize,
		SortByOffset,
	};

public:
	RHIMemoryPool(int16_t inPoolIndex, uint64_t inPoolSize, uint32_t inPoolAlignment, ERHIPoolResourceTypes inSupportedResourceTypes, EFreeListOrder inFreeListOrder);
	virtual ~RHIMemoryPool();

private:

};

NAMESPACE_XYH_END