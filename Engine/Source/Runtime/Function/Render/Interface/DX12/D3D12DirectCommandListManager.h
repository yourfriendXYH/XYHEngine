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
	D3D12ManualFence(D3D12Adapter* inParent);

	// 返回已被 GPU 发出信号的 fence 值。
	// 如果 bUpdateCachedFenceValue 为 false，则只返回缓存值。
	// 否则，从驱动程序查询最新的 fence 值，并更新缓存值。
	uint64_t GetCompletedFenceValue(bool bUpdateCachedFenceValue);

	// 判断给定的围栏值是否已在 GPU 上发出信号。
	bool IsFenceComplete(uint64_t fenceValue, bool bUpdateCachedFenceValue)
	{
		return GetCompletedFenceValue(bUpdateCachedFenceValue) >= fenceValue;
	}

	// 返回下一个将要发出（通知）的值。
	uint64_t GetNextFenceToSignal() const
	{
		//return NextFenceValueTOP.GetValue() + 1;
		return m_nextFenceValueTOP + 1;
	}

	void AdvanceTOP();
	void AdvanceBOP();

private:
	D3D12ManualFence(D3D12ManualFence const&) = delete;
	D3D12ManualFence(D3D12ManualFence&&) = delete;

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