#pragma once
#include <Common.h>
#include <d3d12.h>

NAMESPACE_XYH_BEGIN

class D3D12ConstantBuffer
{
public:
	D3D12ConstantBuffer() = default;
	~D3D12ConstantBuffer() = default;

protected:

	ID3D12Resource* m_resource = nullptr;
};

NAMESPACE_XYH_END