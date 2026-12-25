#define NOMINMAX
#include "D3D12DirectCommandListManager.h"
#include <limits>
#include "D3D12Adapter.h"
#include "D3D12Device.h"
#include <Runtime/Core/Math/Math.h>
#include "Windows/WindowsD3D12Submission.h"
#include "D3D12RHI.h"


NAMESPACE_XYH_BEGIN

template <typename T>
constexpr std::remove_reference_t<T>&& MoveTemp(T&& Obj) noexcept
{
	using CastType = std::remove_reference_t<T>;

	// Validate that we're not being passed an rvalue or a const object - the former is redundant, the latter is almost certainly a mistake
	static_assert(std::is_lvalue_reference_v<T>, "MoveTemp called on an rvalue");
	static_assert(!std::is_same_v<CastType&, const CastType&>, "MoveTemp called on a const object");

	return (CastType&&)Obj;
}

D3D12ManualFence::D3D12ManualFence(D3D12Adapter* inParent)
	: m_parent(inParent)
{
	// 每个Queue对应一个Fence
	// 遍历创建
	for (D3D12Device* device : m_parent->GetDevices())
	{
		for (D3D12Queue& queue : device->GetQueues())
		{
			TRefCountPtr<ID3D12Fence> fence;
			m_parent->GetD3DDevice()->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(fence.GetInitReference()));
			fence->SetName(L"Manual Fence");
			m_fences.insert(std::make_pair<D3D12Queue*, TRefCountPtr<ID3D12Fence>>(&queue, MoveTemp(fence)));
		}
	}
}

uint64_t D3D12ManualFence::GetCompletedFenceValue(bool bUpdateCachedFenceValue)
{
	if (bUpdateCachedFenceValue)
	{
		uint64_t minFenceValue = std::numeric_limits<uint64_t>::max();

		for (auto& [queue, fence] : m_fences)
		{
			minFenceValue = Math::min(fence->GetCompletedValue(), minFenceValue);
		}

		m_completedFenceValue = minFenceValue;
	}
	return m_completedFenceValue;
}

void D3D12ManualFence::AdvanceTOP()
{
	// 多线程
	//check(IsInRenderingThread());
	//NextFenceValueTOP.Increment();
	++m_nextFenceValueTOP;
}

void D3D12ManualFence::AdvanceBOP()
{
	const uint64_t nextValue = ++m_nextFenceValueBOP;

	std::vector<D3D12Payload*> payloads;
	payloads.resize(m_fences.size());

	for (auto& [queue, fence] : m_fences)
	{
		D3D12Payload* payload = new D3D12Payload(*queue);
		// TODO
		//Payload->ManualFencesToSignal.Emplace(Fence.GetReference(), NextValue, nullptr);
		payloads.push_back(payload);
	}

	D3D12RHI::GetD3DRHI()->SubmitPayloads(MoveTemp(payloads));
}

NAMESPACE_XYH_END
