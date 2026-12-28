#include "D3D12Resources.h"
#include <Runtime/Core/Misc/EnumClassFlags.h>
#include <Runtime/Core/EngineMemory.h>
#include <d3dx12_core.h>
#include "D3D12Device.h"
#include "D3D12Util.h"
#include "D3D12Adapter.h"
#include "D3D12PoolAllocator.h"

NAMESPACE_XYH_BEGIN

//Use the Euclidean method to find the GCD
[[nodiscard]] static constexpr int32_t GreatestCommonDivisor(int32_t a, int32_t b)
{
    while (b != 0)
    {
        int32_t t = b;
        b = a % b;
        a = t;
    }
    return a;
}

// LCM = a/gcd * b
// a and b are the number we want to find the lcm
[[nodiscard]] static constexpr int32_t LeastCommonMultiplier(int32_t a, int32_t b)
{
    int32_t CurrentGcd = GreatestCommonDivisor(a, b);
    return CurrentGcd == 0 ? 0 : (a / CurrentGcd) * b;
}


D3D12Heap::D3D12Heap(D3D12Device* parent, RHIGPUMask visibleNodes, HeapId inTraceParentHeapId)
	: D3D12DeviceChild(parent)
	, D3D12MultiNodeGPUObject(parent->GetGPUMask(), visibleNodes)
	, m_traceParentHeapId(inTraceParentHeapId)
{
}

D3D12Heap::~D3D12Heap()
{
	delete m_heap;
	m_heap = nullptr;
}

void D3D12Heap::SetHeap(ID3D12Heap* heapIn, const char* const inName, bool bTrack, bool bForceGetGPUAddress)
{
	m_heap = heapIn;
	m_bTrack = bTrack;
	m_heapName = inName;
	m_heapDesc = m_heap->GetDesc();

	SetD3D12ObjectName(heapIn, inName);

//#if ENABLE_RESIDENCY_MANAGEMENT
//	const bool bMultiGPUEnabled = (GNumExplicitGPUsForRendering > 1);
//	bRequiresResidencyTracking = !bMultiGPUEnabled || IsGPUOnly(HeapDesc.Properties.Type, &HeapDesc.Properties);
//#endif // ENABLE_RESIDENCY_MANAGEMENT

	// 在堆上创建一个放置型（placed）缓冲区资源，用来提取 GPU 虚拟地址——如果我们正在跟踪所有分配的话。
	D3D12Adapter* adapter = GetParentDevice()->GetParentAdapter();
	if ((bForceGetGPUAddress || adapter->IsTrackingAllAllocations())
		&& !(m_heapDesc.Flags & D3D12_HEAP_FLAG_DENY_BUFFERS)
		&& m_heapDesc.Properties.Type == D3D12_HEAP_TYPE_DEFAULT)
	{
		uint64_t heapSize = m_heapDesc.SizeInBytes;
		ID3D12Resource* tempResource;
		const D3D12_RESOURCE_DESC BufDesc = CD3DX12_RESOURCE_DESC::Buffer(heapSize, D3D12_RESOURCE_FLAG_NONE);
		adapter->GetD3DDevice()->CreatePlacedResource(m_heap, 0, &BufDesc, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&tempResource));
		m_GPUVirtualAddress = tempResource->GetGPUVirtualAddress();

//#if UE_MEMORY_TRACE_ENABLED
//		TraceHeapId = MemoryTrace_HeapSpec(TraceParentHeapId, *(FString(InName) + TEXT(" D3D12Heap")));
//		// Calling GetResourceAllocationInfo is not trivial, only do it if memory trace is enabled
//		if (UE_TRACE_CHANNELEXPR_IS_ENABLED(MemAllocChannel))
//		{
//			const D3D12_RESOURCE_DESC ResourceDesc = TempResource->GetDesc();
//			const D3D12_RESOURCE_ALLOCATION_INFO Info = Adapter->GetD3DDevice()->GetResourceAllocationInfo(0, 1, &ResourceDesc);
//			MemoryTrace_Alloc(GPUVirtualAddress, Info.SizeInBytes, Info.Alignment, EMemoryTraceRootHeap::VideoMemory);
//			MemoryTrace_MarkAllocAsHeap(GPUVirtualAddress, TraceHeapId);
//		}
//#endif

//#if TRACK_RESOURCE_ALLOCATIONS
//		if (bTrack)
//		{
//			Adapter->TrackHeapAllocation(this);
//		}
//#endif

	}
}

void D3D12Heap::BeginTrackingResidency(uint64_t Size)
{
//#if ENABLE_RESIDENCY_MANAGEMENT
//	checkf(bRequiresResidencyTracking, TEXT("Residency tracking is not expected for this resource"));
//	checkf(!ResidencyHandle, TEXT("Residency tracking is already initialzied for this resource"));
//	ResidencyHandle = new FD3D12ResidencyHandle;
//	D3DX12Residency::Initialize(*ResidencyHandle, Heap.GetReference(), Size, this);
//	D3DX12Residency::BeginTrackingObject(GetParentDevice()->GetResidencyManager(), *ResidencyHandle);
//#endif // ENABLE_RESIDENCY_MANAGEMENT
}

void D3D12Heap::DisallowTrackingResidency()
{
//#if ENABLE_RESIDENCY_MANAGEMENT
//	checkf(ResidencyHandle == nullptr, TEXT("Can't disallow residency tracking after it has started. Call this function instead of BeginTrackingResidency()."));
//	bRequiresResidencyTracking = false;
//#endif // ENABLE_RESIDENCY_MANAGEMENT
}

void D3D12Heap::DeferDelete()
{	
	// ProcessDeferredDeletionQueue() performs final Release(), but deletion queue itself only holds a raw pointer, so explicit addref is required.
	//AddRef();

	//FD3D12DynamicRHI::GetD3DRHI()->DeferredDelete(this);
}


D3D12Resource::D3D12Resource(D3D12Heap* inHeap)
	: m_heap(inHeap)
{
}

D3D12Buffer::~D3D12Buffer()
{
}


D3D12ResourceLocation::D3D12ResourceLocation(D3D12Device* Parent)
	: D3D12DeviceChild(Parent)
	, m_allocator(nullptr)
{
	Memory::MemZero(m_allocatorData);
}

D3D12ResourceLocation::~D3D12ResourceLocation()
{
	ReleaseResource();
}

void D3D12ResourceLocation::Clear()
{
	InternalClear<true>();
}

template void D3D12ResourceLocation::InternalClear<true>();
template void D3D12ResourceLocation::InternalClear<false>();

template<bool bReleaseResource>
inline void D3D12ResourceLocation::InternalClear()
{
	if (bReleaseResource)
	{
		ReleaseResource();
	}

	// Reset members
	m_type = ResourceLocationType::eUndefined;
	m_underlyingResource = nullptr;
	m_mappedBaseAddress = nullptr;
	m_GPUVirtualAddress = 0;
	m_size = 0;
	m_offsetFromBaseOfResource = 0;
	Memory::MemZero(m_allocatorData);

	m_allocator = nullptr;
	m_allocatorType = AT_Unknown;
}

void D3D12ResourceLocation::TransferOwnership(D3D12ResourceLocation& destination, D3D12ResourceLocation& source)
{
	// 不会保留 bTransient 字段。
	// check(!Destination.bTransient && !Source.bTransient);

	// 保留 owner 字段。
	D3D12BaseShaderResource* dstOwner = destination.m_owner;
	D3D12BaseShaderResource* srcOwner = source.m_owner;

	destination.Clear();
	if (source.GetAllocatorType() == D3D12ResourceLocation::AT_Pool)
	{
		source.GetPoolAllocator()->TransferOwnership(destination, source);
	}
	else
	{
		Memory::Memmove(&destination, &source, sizeof(D3D12ResourceLocation));
	}

//	// update tracked allocation
//#if !PLATFORM_WINDOWS && ENABLE_LOW_LEVEL_MEM_TRACKER
//	if (Source.GetType() == ResourceLocationType::eSubAllocation)
//	{
//		FLowLevelMemTracker::Get().OnLowLevelAllocMoved(ELLMTracker::Default, Destination.GetAddressForLLMTracking(), Source.GetAddressForLLMTracking());
//	}
//#endif

	// 销毁源，但不触发任何资源销毁。
	source.InternalClear<false>();

	destination.m_owner = dstOwner;
	destination.m_owner = srcOwner;
}

void D3D12ResourceLocation::SetResource(D3D12Resource* value)
{
	assert(m_underlyingResource == nullptr);

	m_GPUVirtualAddress = value->GetGPUVirtualAddress();

	m_underlyingResource = value;
}

bool D3D12ResourceLocation::OnAllocationMoved(D3D12ContextArray const& contexts, RHIPoolAllocationData* inNewData, ED3D12Access& outRHIAccess)
{
	RHIPoolAllocationData& allocationData = GetPoolAllocatorPrivateData().poolData;


	return false;
}

bool D3D12ResourceLocation::UnlockPoolData()
{
	return false;
}

void D3D12ResourceLocation::ReleaseResource()
{
}

void D3D12Buffer::GetResourceDescAndAlignment(const RHIBufferCreateDesc& createDesc, D3D12_RESOURCE_DESC& resourceDesc, uint32_t& alignment)
{
	// resourceDesc = CD3DX12_RESOURCE_DESC::Buffer(createDesc.m_size);
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	resourceDesc.Alignment = 0;
	resourceDesc.Width = createDesc.m_size;
	resourceDesc.Height = 1;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.MipLevels = 1;
	resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.SampleDesc.Quality = 0;
	resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	resourceDesc.Flags = D3D12_RESOURCE_FLAG_NONE;

	// 将大小对齐为16，以便在将元素数量除以4时创建RAW缓冲区视图而不丢失任何数据
	resourceDesc.Width = Align(resourceDesc.Width, RHI_RAW_VIEW_ALIGNMENT);

	if (EnumHasAnyFlags(createDesc.m_usage, EBufferUsageFlags::UnorderedAccess))	// UAV
	{
		resourceDesc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
	}

	if (!EnumHasAnyFlags(createDesc.m_usage, EBufferUsageFlags::ShaderResource | EBufferUsageFlags::AccelerationStructure))
	{
		resourceDesc.Flags |= D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;	// 禁止该资源被创建为着色器资源视图
	}

	if (EnumHasAnyFlags(createDesc.m_usage, EBufferUsageFlags::DrawIndirect))
	{
		resourceDesc.Flags |= D3D12_RESOURCE_FLAG_NONE;
	}

	if (EnumHasAnyFlags(createDesc.m_usage, EBufferUsageFlags::Shared))
	{
		resourceDesc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS;
	}

//#if D3D12_RHI_RAYTRACING
//	if (EnumHasAnyFlags(CreateDesc.Usage, EBufferUsageFlags::AccelerationStructure))
//	{
//		ResourceDesc.Flags |= D3D12_RESOURCE_FLAG_RAYTRACING_ACCELERATION_STRUCTURE;
//	}
//#endif

	if (EnumHasAnyFlags(createDesc.m_usage, EBufferUsageFlags::ReservedResource))
	{
		alignment = 65536;
	}
	else
	{
		// 结构化缓冲区和非字节地址缓冲区需要对齐到其步长，以确保能够通过元素偏移量正确地进行寻址。
		alignment = (createDesc.m_stride > 0) && (EnumHasAnyFlags(createDesc.m_usage, EBufferUsageFlags::StructuredBuffer) || !EnumHasAnyFlags(createDesc.m_usage, EBufferUsageFlags::ByteAddressBuffer | EBufferUsageFlags::DrawIndirect)) ?
			LeastCommonMultiplier(createDesc.m_stride, RHI_RAW_VIEW_ALIGNMENT) : RHI_RAW_VIEW_ALIGNMENT;
	}
}

void D3D12Texture::SetSRV2DDesc(DXGI_FORMAT inFormat, int inMipLevels, int inMostDetailMip)
{
	mSRVDesc = {};
	mSRVDesc.Format = inFormat;
	mSRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	mSRVDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	mSRVDesc.Texture2D.MostDetailedMip = inMostDetailMip;
	mSRVDesc.Texture2D.MipLevels = inMipLevels;
}

void D3D12Texture::SetRW2DDesc(DXGI_FORMAT inFormat, int inMipSlice)
{
	mUAVDesc = {};
	mUAVDesc.Format = inFormat;
	mUAVDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
	mUAVDesc.Texture2D.MipSlice = inMipSlice;
}

NAMESPACE_XYH_END

