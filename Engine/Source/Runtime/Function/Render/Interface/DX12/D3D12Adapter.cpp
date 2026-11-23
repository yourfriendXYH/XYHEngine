#include "D3D12Adapter.h"
#include <Runtime/Core/Macro.h>
#include "D3D12Device.h"

NAMESPACE_XYH_BEGIN

D3D12Adapter::D3D12Adapter()
{
}

D3D12Adapter::~D3D12Adapter()
{
	for (size_t i = 0; i < m_devices.size(); i++)
	{
		delete m_devices[i];
		m_devices[i] = nullptr;
	}

	// 释放dxgiFactory
}

void D3D12Adapter::CreateDXGIFactory()
{
	CreateDXGIFactory4(m_dxgiFactory);
}

void D3D12Adapter::CreateDXGIFactory4(IDXGIFactory4*& dxgiFactory4)
{
	// 创建DXGI
	UINT dxgiFactoryFlag = 0u;
	HRESULT hResult = CreateDXGIFactory2(dxgiFactoryFlag, IID_PPV_ARGS(&dxgiFactory4));
	if (FAILED(hResult))
	{
		LOG_ERROR("create dxgi factory failed!");
		return;
	}
}

HRESULT D3D12Adapter::EnumAdapters(IDXGIAdapter1** TempAdapter) const
{
	HRESULT hResult = 0;
	// 获取设备
	int adapterIndex = 0;
	bool adapterFound = false;
	// 遍历显卡接口
	while (m_dxgiFactory->EnumAdapters1(adapterIndex, TempAdapter) != DXGI_ERROR_NOT_FOUND)
	{
		DXGI_ADAPTER_DESC1 desc{};
		m_dxgiAdapter->GetDesc1(&desc);
		// 跳过软渲染
		if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
		{
			continue;
		}

		// 查找设备（大于11版本才有compute shader）
		hResult = D3D12CreateDevice(m_dxgiAdapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), nullptr);
		if (SUCCEEDED(hResult))
		{
			adapterFound = true;
			break;
		}
		++adapterIndex;
	}

	if (!adapterFound)
	{
		LOG_ERROR("not found adapter!");
		return hResult;
	}
	return hResult;
}

void D3D12Adapter::CreateRootDevice()
{
	CreateDXGIFactory();

	EnumAdapters(&m_dxgiAdapter);

	HRESULT hResult = D3D12CreateDevice(m_dxgiAdapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_rootDevice));
	if (FAILED(hResult))
	{
		LOG_ERROR("create device failed!");
		return;
	}
}

void D3D12Adapter::InitializeDevices()
{
	if (!m_rootDevice)
	{
		CreateRootDevice();

		m_devices[0] = new D3D12Device(RHIGPUMask::FromIndex(0), this);
		m_devices[0]->SetupAfterDeviceCreation();
	}
}

NAMESPACE_XYH_END

