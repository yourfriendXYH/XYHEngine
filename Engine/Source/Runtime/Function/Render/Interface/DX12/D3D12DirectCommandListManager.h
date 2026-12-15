#pragma once
#include <map>
#include <Runtime/Core/Templates/RefCounting.h>
#include <d3d12.h>

NAMESPACE_XYH_BEGIN

class D3D12Adapter;
class D3D12Queue;

class D3D12ManualFence final
{
public:
	D3D12ManualFence(D3D12ManualFence const&) = delete;
	D3D12ManualFence(D3D12ManualFence&&) = delete;

	D3D12ManualFence(D3D12Adapter* InParent);

	// Returned the fence value which has been signaled by the GPU.
	// If bUpdateCachedFenceValue is false, only the cached value is returned.
	// Otherwise, the latest fence value is queried from the driver, and the cached value is updated.
	uint64_t GetCompletedFenceValue(bool bUpdateCachedFenceValue);

	// Determines if the given fence value has been signaled on the GPU.
	bool IsFenceComplete(uint64_t fenceValue, bool bUpdateCachedFenceValue)
	{
		return GetCompletedFenceValue(bUpdateCachedFenceValue) >= fenceValue;
	}

	// Returns the next value to be signaled.
	uint64_t GetNextFenceToSignal() const
	{
		//return NextFenceValueTOP.GetValue() + 1;
		return m_nextFenceValueTOP + 1;
	}

	void AdvanceTOP();
	void AdvanceBOP();

public:
	D3D12Adapter* const m_parent;

	std::map<D3D12Queue*, TRefCountPtr<ID3D12Fence>> m_fences;

	// 多线程
	//FThreadSafeCounter NextFenceValueTOP = 0;
	int m_nextFenceValueTOP = 0;
	uint64_t m_nextFenceValueBOP = 0;
	uint64_t m_completedFenceValue = 0;
};

NAMESPACE_XYH_END