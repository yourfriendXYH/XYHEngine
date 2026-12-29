#pragma once
#include <Common.h>
#include <atomic>
#include <Runtime/Core/Templates/RefCounting.h>
#include <Runtime/Function/Render/Interface/RHIResources.h>
#include <Runtime/Function/Render/Interface/RHIPoolAllocator.h>
#include <d3d12.h>
#include "D3D12Access.h"
#include "D3D12RHICommon.h"
#include "D3D12Util.h"
#include "D3D12CommandContext.h"

NAMESPACE_XYH_BEGIN

class D3D12PoolAllocator;

template <typename T>
constexpr T Align(T Val, uint64_t Alignment)
{
	return (T)(((uint64_t)Val + Alignment - 1) & ~(Alignment - 1));
}

enum class ED3D12ResourceStateMode
{
	Default,	// 根据标志决定是否需要跟踪
	SingleState,
	MultiState,
};

class D3D12Heap : public D3D12DeviceChild, public D3D12MultiNodeGPUObject
{
public:
	D3D12Heap(D3D12Device* parent, RHIGPUMask visibleNodes, HeapId inTraceParentHeapId = 0);
	~D3D12Heap();

	inline ID3D12Heap* GetHeap() const { return m_heap; }
	void SetHeap(ID3D12Heap* heapIn, const char* const inName, bool bTrack = true, bool bForceGetGPUAddress = false);

	void BeginTrackingResidency(uint64_t Size);
	void DisallowTrackingResidency(); // Part of workaround for UE-174791 and UE-202367

	void DeferDelete();
	uint32_t AddRef() { return ++m_numRefs; }
	uint32_t Release()
	{
		uint32_t Refs = --m_numRefs;
		if (Refs == 0)
		{
			DeferDelete();
		}
		return Refs;
	}
	uint32_t GetRefCount() const { return m_numRefs; }

	inline std::string GetName() const { return m_heapName; }
	inline D3D12_HEAP_DESC GetHeapDesc() const { return m_heapDesc; }

	//	inline TConstArrayView<FD3D12ResidencyHandle*> GetResidencyHandles()
	//	{
	//#if ENABLE_RESIDENCY_MANAGEMENT
	//		if (bRequiresResidencyTracking)
	//		{
	//			checkf(ResidencyHandle, TEXT("Resource requires residency tracking, but BeginTrackingResidency() was not called."));
	//			return MakeArrayView(&ResidencyHandle, 1);
	//		}
	//		else
	//#endif // ENABLE_RESIDENCY_MANAGEMENT
	//		{
	//			return {};
	//		}
	//	}

	inline D3D12_GPU_VIRTUAL_ADDRESS GetGPUVirtualAddress() const { return m_GPUVirtualAddress; }

	inline void SetIsTransient(bool bInIsTransient) { m_bIsTransient = bInIsTransient; }
	inline bool GetIsTransient() const { return m_bIsTransient; }

private:

	ID3D12Heap* m_heap;
	std::string m_heapName;
	bool m_bTrack = true;
	D3D12_HEAP_DESC m_heapDesc;
	D3D12_GPU_VIRTUAL_ADDRESS m_GPUVirtualAddress = 0;
	//D3D12ResidencyHandle* ResidencyHandle = nullptr; // Residency handle owned by this object
	HeapId m_traceHeapId;
	HeapId m_traceParentHeapId;
	bool m_bIsTransient = false; // Whether this is a transient heap
	std::atomic<uint32_t> m_numRefs{ 0 };
	//bool m_bRequiresResidencyTracking = bool(ENABLE_RESIDENCY_MANAGEMENT);
};

class D3D12Resource
{
public:
	D3D12Resource(D3D12Heap* inHeap);
	~D3D12Resource() {}

	struct FD3D12ResourceTypeHelper
	{
		FD3D12ResourceTypeHelper(const D3D12_RESOURCE_DESC& Desc, D3D12_HEAP_TYPE HeapType) :
			bSRV(!EnumHasAnyFlags(Desc.Flags, D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE)),
			bDSV(EnumHasAnyFlags(Desc.Flags, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL)),
			bRTV(EnumHasAnyFlags(Desc.Flags, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET)),
			bUAV(EnumHasAnyFlags(Desc.Flags, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS)),
			bWritable(bDSV || bRTV || bUAV),
			bSRVOnly(bSRV && !bWritable),
			bBuffer(Desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER),
			bReadBackResource(HeapType == D3D12_HEAP_TYPE_READBACK)
		{
		}

		ED3D12Access GetOptimalInitialD3D12Access(ED3D12Access InD3D12Access, bool bAccurateWriteableStates) const
		{
			// Ignore the requested resource state for non tracked resource because RHI will assume it's always in default resource 
			// state then when a transition is required (will transition via scoped push/pop to requested state)
			if (!bSRVOnly && InD3D12Access != ED3D12Access::Unknown)
			{
				return InD3D12Access;
			}

			if (bSRVOnly)
			{
				return ED3D12Access::SRVGraphics;
			}
			else if (bBuffer && !bUAV)
			{
				return (bReadBackResource) ? ED3D12Access::CopyDest : ED3D12Access::GenericRead;
			}
			else if (bWritable && bAccurateWriteableStates)
			{
				if (bDSV)
				{
					return ED3D12Access::DSVWrite;
				}
				else if (bRTV)
				{
					return ED3D12Access::RTV;
				}
				else if (bUAV)
				{
					return ED3D12Access::UAVMask;
				}
			}

			return ED3D12Access::Common;
		}

		const uint32_t bSRV : 1;
		const uint32_t bDSV : 1;
		const uint32_t bRTV : 1;
		const uint32_t bUAV : 1;
		const uint32_t bWritable : 1;
		const uint32_t bSRVOnly : 1;
		const uint32_t bBuffer : 1;
		const uint32_t bReadBackResource : 1;
	};

	inline void* Map(const D3D12_RANGE* readRange = nullptr)
	{
		if (m_numMapCalls == 0)
		{
			//check(Resource);
			//check(ResourceBaseAddress == nullptr);
			//VERIFYD3D12RESULT(Resource->Map(0, ReadRange, &ResourceBaseAddress));
			m_resource->Map(0, readRange, &m_resourceBaseAddress);
		}
		else
		{
			//check(ResourceBaseAddress);
		}
		++m_numMapCalls;

		return m_resourceBaseAddress;
	}

	D3D12_HEAP_TYPE GetHeapType() const { return m_heapType; }
	D3D12_GPU_VIRTUAL_ADDRESS GetGPUVirtualAddress() const { return m_GPUVirtualAddress; }

	inline bool IsPlacedResource() const { return m_heap.GetReference() != nullptr; }

private:
	ID3D12Resource* m_resource = nullptr;

	D3D12_GPU_VIRTUAL_ADDRESS m_GPUVirtualAddress{};
	void* m_resourceBaseAddress = nullptr;

	TRefCountPtr<D3D12Heap> m_heap;

	D3D12_HEAP_TYPE m_heapType;

	int32_t m_numMapCalls = 0;
};

typedef class D3D12BuddyAllocator D3D12BaseAllocatorType;

struct D3D12BuddyAllocatorPrivateData
{
public:
	void Init()
	{
		offset = 0;
		order = 0;
	}
public:
	uint32_t offset;
	uint32_t order;
};

struct D3D12PoolAllocatorPrivateData
{
public:
	void Init()
	{
		poolData.Reset();
	}
public:
	RHIPoolAllocationData poolData;
};

class D3D12BaseShaderResource;

class D3D12ResourceLocation : public D3D12DeviceChild//, public Noncopyable
{
public:
	// GPU内存“地址簿”的账目类型
	enum class ResourceLocationType : uint8_t
	{
		eUndefined,
		eStandAlone,	// 独立专属资源：大于池门槛的分配, AsStandAlone()设置
		eSubAllocation,	// 大资源里抠出来的一角：FD3D12BuddyAllocator / MultiBuddyAllocator
		eFastAllocation,	// 常量环形堆页内的一段：FD3D12FastAllocator (FastConstantAllocator)
		eMultiFrameFastAllocation,	// 同上,但允许跨多帧使用(上传堆那条路)：UploadHeapAllocator / FastAllocator 的多帧模式
		eAliased, // XR HMDs are the only use cases 多个 Location指向同一个ID3D12Resource(资源级别名)
		eNodeReference,	// 另一张GPU上同一个资源的镜像引用(mGPU)，多GPU时适用
		eHeapAliased,	// 多个Location 指向同一个ID3D12Heap(堆级别名, 各挂自己的placed resource)：AsHeapAliased(),堆共享、资源独立
	};

	enum EAllocatorType : uint8_t
	{
		AT_Default, // FD3D12BaseAllocatorType
		AT_Pool,	// FD3D12PoolAllocator
		AT_Unknown = 0xff
	};

public:
	D3D12ResourceLocation(D3D12Device* Parent);
	D3D12ResourceLocation(D3D12ResourceLocation&& Other)
		: D3D12ResourceLocation(Other.GetParentDevice())
	{
		TransferOwnership(*this, Other);
	}

	~D3D12ResourceLocation();

	void Clear();

	// 转移所有权
	static void TransferOwnership(D3D12ResourceLocation& destination, D3D12ResourceLocation& source);

	void SetOwner(D3D12BaseShaderResource* inOwner) { m_owner = inOwner; };
	void SetType(ResourceLocationType value) { m_type = value; }
	void SetResource(D3D12Resource* value);

	void SetAllocator(D3D12BaseAllocatorType* Value) { m_allocator = Value; m_allocatorType = AT_Default; }
	void SetPoolAllocator(D3D12PoolAllocator* Value) { m_poolAllocator = Value; m_allocatorType = AT_Pool; }

	void ClearAllocator()
	{
		m_allocator = nullptr;
		m_allocatorType = AT_Unknown;
	}

	void SetMappedBaseAddress(void* value) { m_mappedBaseAddress = value; }
	void SetGPUVirtualAddress(D3D12_GPU_VIRTUAL_ADDRESS value) { m_GPUVirtualAddress = value; }
	void SetOffsetFromBaseOfResource(uint64_t value) { m_offsetFromBaseOfResource = value; }
	void SetSize(uint64_t value) { m_size = value; }

	// Getters
	ResourceLocationType GetType() const { return m_type; }
	EAllocatorType GetAllocatorType() const { return m_allocatorType; }
	D3D12BaseAllocatorType* GetAllocator() { assert(AT_Default == m_allocatorType); return m_allocator; }
	D3D12PoolAllocator* GetPoolAllocator() { assert(AT_Pool == m_allocatorType); return m_poolAllocator; }
	D3D12Resource* GetResource() const { return m_underlyingResource; }
	void* GetMappedBaseAddress() const { return m_mappedBaseAddress; }
	D3D12_GPU_VIRTUAL_ADDRESS GetGPUVirtualAddress() const { return m_GPUVirtualAddress; }
	uint64_t GetOffsetFromBaseOfResource() const { return m_offsetFromBaseOfResource; }
	uint64_t GetSize() const { return m_size; }
	D3D12BuddyAllocatorPrivateData& GetBuddyAllocatorPrivateData() { return m_allocatorData.BuddyAllocatorPrivateData; }
	D3D12PoolAllocatorPrivateData& GetPoolAllocatorPrivateData() { return m_allocatorData.PoolAllocatorPrivateData; }

	// 池分配专用的函数
	bool OnAllocationMoved(D3D12ContextArray const& contexts, RHIPoolAllocationData* inNewData, ED3D12Access& outRHIAccess);
	bool UnlockPoolData();

	bool IsValid() const { return m_type != ResourceLocationType::eUndefined; }

	void AsStandAlone(D3D12Resource* resource, uint64_t inSize = 0, bool bInIsTransient = false, const D3D12_HEAP_PROPERTIES* customHeapProperties = nullptr);
	bool IsStandaloneOrPooledPlacedResource() const;

	void AsHeapAliased(D3D12Resource* resource)
	{
		SetType(D3D12ResourceLocation::ResourceLocationType::eHeapAliased);
		SetResource(resource);
		SetSize(0);

		if (IsCPUWritable(resource->GetHeapType()))
		{
			D3D12_RANGE range = { 0, 0 };
			SetMappedBaseAddress(resource->Map(&range));
		}
		SetGPUVirtualAddress(resource->GetGPUVirtualAddress());
	}

	void AsFastAllocation(D3D12Resource* resource, uint32_t bufferSize, D3D12_GPU_VIRTUAL_ADDRESS GPUBase, void* CPUBase, uint64_t resourceOffsetBase, uint64_t offset, bool bMultiFrame = false)
	{
		if (bMultiFrame)
		{
			//resource->AddRef();
			SetType(ResourceLocationType::eMultiFrameFastAllocation);
		}
		else
		{
			SetType(ResourceLocationType::eFastAllocation);
		}
		SetResource(resource);
		SetSize(bufferSize);
		SetOffsetFromBaseOfResource(resourceOffsetBase + offset);

		if (CPUBase != nullptr)
		{
			SetMappedBaseAddress((uint8_t*)CPUBase + offset);
		}
		SetGPUVirtualAddress(GPUBase + offset);
	}

#if D3D12RHI_SUPPORTS_ALIASED_RHI_RESOURCES
	// XR 插件会对纹理做别名（alias），因此这允许两个或更多资源位置引用同一个底层资源。
	// 我们应尽可能避免这种情况，因为它需要昂贵的引用计数，并且会使资源所有权模型复杂化。
	static void Alias(FD3D12ResourceLocation& Destination, FD3D12ResourceLocation& Source);
#endif

	static void RederenceNode(D3D12Device* nodeDevice, D3D12ResourceLocation& destination, D3D12ResourceLocation& source);

	bool IsAliased() const
	{
		return (m_type == ResourceLocationType::eAliased) || (m_type == ResourceLocationType::eHeapAliased);
	}

	void SetTransient(bool bInTransient)
	{
		m_bTransient = bInTransient;
	}
	bool IsTransient() const
	{
		return m_bTransient;
	}

	void* GetAddressForLLMTracking() const
	{
		return (uint8_t*)this + 1;
	}

private:
	template<bool bReleaseResource>
	void InternalClear();

	void ReleaseResource();
	void UpdateStandAloneStats(bool bIncrement);

private:
	D3D12BaseShaderResource* m_owner = nullptr;

	D3D12Resource* m_underlyingResource = nullptr;

	ResourceLocationType m_type{ ResourceLocationType::eUndefined };

	// 这属于哪个分配器？
	union
	{
		D3D12BaseAllocatorType* m_allocator;
		D3D12PoolAllocator* m_poolAllocator;
	};
	EAllocatorType m_allocatorType{ AT_Unknown };

	union PrivateAllocatorData
	{
		D3D12BuddyAllocatorPrivateData BuddyAllocatorPrivateData;
		D3D12PoolAllocatorPrivateData PoolAllocatorPrivateData;
	}m_allocatorData;

	// 注意：这些值指向的是该位置的起始处（包含任何填充），而不是底层资源的起始处。
	void* m_mappedBaseAddress = nullptr;
	D3D12_GPU_VIRTUAL_ADDRESS m_GPUVirtualAddress{};
	uint64_t m_offsetFromBaseOfResource{};

	// The size the application asked for
	uint64_t m_size{};

	bool m_bTransient{ false };
};

class D3D12BaseShaderResource : public D3D12DeviceChild
{
public:
	D3D12BaseShaderResource(D3D12Device* inParent)
		: D3D12DeviceChild(inParent)
		, m_resourceLocation(inParent)
	{

	}

	~D3D12BaseShaderResource()
	{

	}

public:

	D3D12ResourceLocation m_resourceLocation;
};

class D3D12Buffer : public RHIBuffer
{
public:
	D3D12Buffer(const RHIBufferCreateDesc& InCreateDesc)
		:
		RHIBuffer(InCreateDesc)
	{
	}
	virtual ~D3D12Buffer();

	// 将RHIBufferCreateDesc转换为D3D12_RESOURCE_DESC，并buffer的对齐值
	// UE5.8
	static void GetResourceDescAndAlignment(const RHIBufferCreateDesc& createDesc, D3D12_RESOURCE_DESC& resourceDesc, uint32_t& alignment);

public:

	ID3D12Resource* m_resource = nullptr;

	D3D12_RESOURCE_STATES m_state;

	uint32_t m_bufferAlignment = 0;
};

class D3D12Texture : public RHITexture
{
public:
	D3D12Texture() = default;
	~D3D12Texture() {};

private:

	// test
public:

	bool m_bIsRT;

	D3D12_CLEAR_VALUE m_clearValue;
	DXGI_FORMAT m_format;
	DXGI_FORMAT m_SRVFormat;
	D3D12_RESOURCE_DIMENSION m_resourceDimension;

	union
	{
		DXGI_FORMAT m_RTVFormat;
		DXGI_FORMAT m_DSVFormat;
	};

	ID3D12Resource* m_underlyingResource;

	D3D12_SHADER_RESOURCE_VIEW_DESC mSRVDesc;
	D3D12_UNORDERED_ACCESS_VIEW_DESC mUAVDesc;

	void SetSRV2DDesc(DXGI_FORMAT inFormat, int inMipLevels = 1, int inMostDetailMip = 0);

	void SetRW2DDesc(DXGI_FORMAT inFormat, int inMipSlice = 0);
};

NAMESPACE_XYH_END

