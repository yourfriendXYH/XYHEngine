#pragma once
#include <Common.h>
#include <d3d12.h>
#include <array>
#include <memory>
#include <dxgi1_4.h>
#include "D3D12DirectCommandListManager.h"

NAMESPACE_XYH_BEGIN

class D3D12Device;

class D3D12Adapter
{
public:
	D3D12Adapter();
	virtual ~D3D12Adapter();

	ID3D12Device* GetD3DDevice() const { return m_rootDevice; }
	IDXGIFactory4* GetDXGIFactory4() const { return m_dxgiFactory; }

	void CreateDXGIFactory();
	static void CreateDXGIFactory4(IDXGIFactory4*& dxgiFactory4);
	HRESULT EnumAdapters(IDXGIAdapter1** TempAdapter) const;

	void CreateRootDevice();

	void InitializeDevices();

	bool IsTrackingAllAllocations() const { return m_bTrackAllAllocation; }

	inline D3D12ManualFence& GetFrameFence()
	{
		assert(m_frameFence);
		return *m_frameFence;
	}

	// TODO
	//TConstArrayView<FD3D12Device*> GetDevices() const
	//{
	//	return MakeArrayView(Devices.GetData(), GNumExplicitGPUsForRendering);
	//}
	const std::array<D3D12Device*, 1>& GetDevices() const
	{
		return m_devices;
	}

protected:
	UINT m_dxgiFactoryFlag = 0u;
	IDXGIFactory4* m_dxgiFactory = nullptr;	// DXGI

	IDXGIAdapter1* m_dxgiAdapter = nullptr;	// 显卡接口

	ID3D12Device* m_rootDevice = nullptr;

	bool m_bTrackAllAllocation = false;
	
	std::array<D3D12Device*, 1> m_devices;

	std::unique_ptr<D3D12ManualFence> m_frameFence;

private:

};

NAMESPACE_XYH_END