#pragma once
#include <Common.h>
#include <Runtime/Function/Render/Interface/MultiGPU.h>

NAMESPACE_XYH_BEGIN

class D3D12Adapter;
class D3D12Device;

class D3D12AdapterChild
{
public:
	D3D12AdapterChild(D3D12Adapter* inParentAdapter)
		: m_parentAdapter(inParentAdapter)
	{
	}

	D3D12Adapter* GetParentAdapter() const
	{
		assert(m_parentAdapter != nullptr);
		return m_parentAdapter;
	}

	inline void SetParentAdapter(D3D12Adapter* inParentAdapter)
	{
		assert(m_parentAdapter == nullptr);
		m_parentAdapter = inParentAdapter;
	}

protected:
	D3D12Adapter* m_parentAdapter = nullptr;
};

class D3D12DeviceChild
{
public:
	D3D12DeviceChild(D3D12Device* inParentDevice)
		: m_parentDevice(inParentDevice)
	{
	}

	D3D12Device* GetParentDevice() const
	{
		return m_parentDevice;
	}

	inline void SetParentDevice(D3D12Device* inParentDevice)
	{
		m_parentDevice = inParentDevice;
	}

protected:
	D3D12Device* m_parentDevice = nullptr;
};

class D3D12GPUObject
{
public:
	D3D12GPUObject(RHIGPUMask InGPUMask, RHIGPUMask InVisibiltyMask)
	{
	}

	constexpr RHIGPUMask GetGPUMask() const { return RHIGPUMask::GPU0(); }
	constexpr RHIGPUMask GetVisibilityMask() const { return RHIGPUMask::GPU0(); }
};

class D3D12SingleNodeGPUObject : public D3D12GPUObject
{
public:
	D3D12SingleNodeGPUObject(RHIGPUMask NodeMask)
		: D3D12GPUObject(NodeMask, NodeMask)
	{
	}

	constexpr uint32_t GetGPUIndex() const { return 0; }
};

class D3D12MultiNodeGPUObject : public D3D12GPUObject
{
public:
	D3D12MultiNodeGPUObject(RHIGPUMask NodeMask, RHIGPUMask VisibiltyMask)
		: D3D12GPUObject(NodeMask, VisibiltyMask)
	{
		assert(NodeMask.Intersects(VisibiltyMask));// GPU对象必须在其所属设备上可见
	}
};

NAMESPACE_XYH_END