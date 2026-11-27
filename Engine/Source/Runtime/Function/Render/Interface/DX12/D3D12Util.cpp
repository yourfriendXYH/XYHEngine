#include "D3D12Util.h"

NAMESPACE_XYH_BEGIN


void SetD3D12ObjectName(ID3D12Object* object, const char* name)
{
	if (object && name)
	{
		//object->SetName();
	}
}


void D3D12Util::CreateResource(
	ID3D12Resource*& outResource,
	ID3D12Device* pDevice,
	D3D12_HEAP_TYPE heapType,
	D3D12_RESOURCE_DIMENSION dimension,
	UINT width,
	UINT height,
	UINT16 mipLevels,
	DXGI_FORMAT format,
	UINT sampleCount,
	D3D12_TEXTURE_LAYOUT layout,
	D3D12_RESOURCE_FLAGS flags,
	D3D12_RESOURCE_STATES resStates,
	D3D12_CLEAR_VALUE* pClearValue)
{
	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.Type = heapType;	// 内存放的位置

	D3D12_RESOURCE_DESC resourceDesc{};
	resourceDesc.Dimension = dimension;
	resourceDesc.Alignment = 0;
	resourceDesc.Width = width;
	resourceDesc.Height = height;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.MipLevels = mipLevels;
	resourceDesc.Format = format;
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.SampleDesc.Quality = 0;
	resourceDesc.Layout = layout;	// 拿去干嘛
	resourceDesc.Flags = flags;	// 用途

	pDevice->CreateCommittedResource(
		&heapProperties,
		D3D12_HEAP_FLAG_NONE,
		&resourceDesc,
		resStates,
		pClearValue,
		IID_PPV_ARGS(&outResource)
	);

	return;
}

void D3D12Util::CreateCommittedResource(
	ID3D12Device* pDevice, 
	ID3D12Resource*& outResource,
	const D3D12_HEAP_PROPERTIES& inHeap,
	const D3D12_RESOURCE_DESC& inDesc, 
	D3D12_RESOURCE_STATES resStates,
	D3D12_CLEAR_VALUE* pClearValue)
{
	pDevice->CreateCommittedResource(
		&inHeap,
		D3D12_HEAP_FLAG_NONE,
		&inDesc,
		resStates,
		pClearValue,
		IID_PPV_ARGS(&outResource)
	);
}

ID3D12Resource* D3D12Util::CreateBufferObject(ID3D12GraphicsCommandList* pCommandList, ID3D12Device* pDevice, void* pData, int dataLength, D3D12_RESOURCE_STATES dstStates)
{
	ID3D12Resource* pBufferObject = nullptr;
	D3D12Util::CreateResource(
		pBufferObject,
		pDevice,
		D3D12_HEAP_TYPE_DEFAULT,
		D3D12_RESOURCE_DIMENSION_BUFFER,
		dataLength,
		1,
		1,
		DXGI_FORMAT_UNKNOWN,
		1,
		D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
		D3D12_RESOURCE_FLAG_NONE,
		D3D12_RESOURCE_STATE_COMMON,
		nullptr
	);

	// 写入数据
	D3D12_RESOURCE_DESC desc = pBufferObject->GetDesc();
	UINT64 totalBytes = 0;
	UINT64 rowSizeInBytes = 0;
	UINT numRows = 0;
	D3D12_PLACED_SUBRESOURCE_FOOTPRINT subresourceFootprint;
	pDevice->GetCopyableFootprints(
		&desc,
		0, 1, 0,
		&subresourceFootprint,
		&numRows,
		&rowSizeInBytes,
		&totalBytes
	);

	ID3D12Resource* pTempBufferObject = nullptr;
	D3D12Util::CreateResource(
		pTempBufferObject,
		pDevice,
		D3D12_HEAP_TYPE_UPLOAD,
		D3D12_RESOURCE_DIMENSION_BUFFER,
		dataLength,
		1,
		1,
		DXGI_FORMAT_UNKNOWN,
		1,
		D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
		D3D12_RESOURCE_FLAG_NONE,
		D3D12_RESOURCE_STATE_GENERIC_READ,
		nullptr
	);

	BYTE* pWriteData;
	pTempBufferObject->Map(0, nullptr, reinterpret_cast<void**>(&pWriteData));
	BYTE* pDst = reinterpret_cast<BYTE*>(pWriteData + subresourceFootprint.Offset);
	BYTE* pSrcData = reinterpret_cast<BYTE*>(pData);
	for (UINT i = 0; i < numRows; ++i)
	{
		memcpy(pDst + subresourceFootprint.Footprint.RowPitch * i, pSrcData + rowSizeInBytes * i, rowSizeInBytes);
	}
	pTempBufferObject->Unmap(0, nullptr);
	pCommandList->CopyBufferRegion(pBufferObject, 0, pTempBufferObject, 0, subresourceFootprint.Footprint.Width);
	//pTempBufferObject->Release();
	D3D12_RESOURCE_BARRIER barrier = InitResourceBarrier(pBufferObject, D3D12_RESOURCE_STATE_COPY_DEST, dstStates);
	pCommandList->ResourceBarrier(1, &barrier);
	return pBufferObject;
}

ID3D12Resource* D3D12Util::CreateConstantBufferObject(ID3D12Device* pDevice, int dataLength)
{
	ID3D12Resource* pBufferObject = nullptr;
	D3D12Util::CreateResource(
		pBufferObject,
		pDevice,
		D3D12_HEAP_TYPE_UPLOAD,
		D3D12_RESOURCE_DIMENSION_BUFFER,
		dataLength,
		1,
		1,
		DXGI_FORMAT_UNKNOWN,
		1,
		D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
		D3D12_RESOURCE_FLAG_NONE,
		D3D12_RESOURCE_STATE_GENERIC_READ,
		nullptr
	);
	return pBufferObject;
}

void D3D12Util::UpdateConstantBuffer(ID3D12Resource* pConstantBuffer, const void* pData, int dataLength)
{
	D3D12_RANGE range = { 0 };
	unsigned char* pBuffer = nullptr;
	pConstantBuffer->Map(0, &range, reinterpret_cast<void**>(&pBuffer));
	memcpy(pBuffer, pData, dataLength);
	pConstantBuffer->Unmap(0, nullptr);
}

D3D12_RESOURCE_BARRIER D3D12Util::InitResourceBarrier(ID3D12Resource* pResource, D3D12_RESOURCE_STATES srcState, D3D12_RESOURCE_STATES dstState)
{
	D3D12_RESOURCE_BARRIER resourceBarrier{};
	memset(&resourceBarrier, 0, sizeof(resourceBarrier));
	resourceBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	resourceBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	resourceBarrier.Transition.pResource = pResource;
	resourceBarrier.Transition.StateBefore = srcState;
	resourceBarrier.Transition.StateAfter = dstState;
	resourceBarrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	return resourceBarrier;
}

D3D12_RESOURCE_STATES D3D12Util::GetD3D12ResourceState(ED3D12Access InD3D12Access)
{
	const ED3D12Access D3D12AccessWithoutDiscard = InD3D12Access & ~ED3D12Access::Discard;

	// Add switch for common states (should cover all writeable states)
	switch (D3D12AccessWithoutDiscard)
	{
		// Common is a state all its own
	case ED3D12Access::Common:				return D3D12_RESOURCE_STATE_COMMON;

		// All single write states
	case ED3D12Access::RTV:					return D3D12_RESOURCE_STATE_RENDER_TARGET;
#if D3D12_RHI_RAYTRACING
	case ED3D12Access::BVHRead:
	case ED3D12Access::BVHWrite:				return D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE;
#endif
	case ED3D12Access::UAVMask:
	case ED3D12Access::UAVCompute:
	case ED3D12Access::UAVGraphics:			return D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
	case ED3D12Access::DSVWrite:				return D3D12_RESOURCE_STATE_DEPTH_WRITE;
	case ED3D12Access::CopyDest:				return D3D12_RESOURCE_STATE_COPY_DEST;
	case ED3D12Access::ResolveDst:			return D3D12_RESOURCE_STATE_RESOLVE_DEST;
	case ED3D12Access::Present:				return D3D12_RESOURCE_STATE_PRESENT;

		// Generic read for mask read states
	case ED3D12Access::GenericRead:
	case ED3D12Access::ReadOnlyMask:
	case ED3D12Access::ReadOnlyExclusiveMask:	return D3D12_RESOURCE_STATE_GENERIC_READ;
	default:
	{
		D3D12_RESOURCE_STATES ExtraReadState = {};

		//if (InRHID3D12Texture)
		//{
		//	// 			if (InRHID3D12Texture->GetResource()->IsDepthStencilResource())
		//	// 			{
		//	// 				ExtraReadState |= D3D12_RESOURCE_STATE_DEPTH_READ;
		//	// 			}

		//	if (InRHID3D12Texture->SkipsFastClearFinalize())
		//	{
		//		ExtraReadState |= GetSkipFastClearEliminateStateFlags();
		//	}
		//}

		// Special case for DSV read & write (Depth write allows depth read as well in D3D)
		if (D3D12AccessWithoutDiscard == ED3D12Access(ED3D12Access::DSVRead | ED3D12Access::DSVWrite))
		{
			return D3D12_RESOURCE_STATE_DEPTH_WRITE;
		}
#if D3D12_RHI_RAYTRACING
		else if (EnumHasAnyFlags(D3D12AccessWithoutDiscard, ED3D12Access::BVHRead | ED3D12Access::BVHWrite))
		{
			return D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE;
		}
#endif
		else
		{
			// Should be combination from read only flags (write flags covered above)

			D3D12_RESOURCE_STATES State = D3D12_RESOURCE_STATE_COMMON;

			// Translate the requested after state to a D3D state
			if (EnumHasAnyFlags(D3D12AccessWithoutDiscard, ED3D12Access::SRVGraphics)/* && InQueueType == ED3D12QueueType::Direct*/)
			{
				State |= D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | ExtraReadState;
			}
			if (EnumHasAnyFlags(D3D12AccessWithoutDiscard, ED3D12Access::SRVCompute))
			{
				State |= D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | ExtraReadState;
			}
			if (EnumHasAnyFlags(D3D12AccessWithoutDiscard, ED3D12Access::VertexOrIndexBuffer)/* && InQueueType == ED3D12QueueType::Direct*/)
			{
				State |= D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER | D3D12_RESOURCE_STATE_INDEX_BUFFER;
			}
			if (EnumHasAnyFlags(D3D12AccessWithoutDiscard, ED3D12Access::CopySrc))
			{
				State |= D3D12_RESOURCE_STATE_COPY_SOURCE;
			}
			if (EnumHasAnyFlags(D3D12AccessWithoutDiscard, ED3D12Access::IndirectArgs))
			{
				State |= D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT;
			}
			if (EnumHasAnyFlags(D3D12AccessWithoutDiscard, ED3D12Access::ResolveSrc)/* && InQueueType == ED3D12QueueType::Direct*/)
			{
				State |= D3D12_RESOURCE_STATE_RESOLVE_SOURCE;
			}
			if (EnumHasAnyFlags(D3D12AccessWithoutDiscard, ED3D12Access::DSVRead)/* && InQueueType == ED3D12QueueType::Direct*/)
			{
				State |= D3D12_RESOURCE_STATE_DEPTH_READ;
			}
			if (EnumHasAnyFlags(D3D12AccessWithoutDiscard, ED3D12Access::ShadingRateSource)/* && InQueueType == ED3D12QueueType::Direct*/)
			{
//#if !UE_BUILD_SHIPPING
//				//if (GRHISupportsAttachmentVariableRateShading == false)
//				//{
//				//	static bool bLogOnce = true;
//				//	if (bLogOnce)
//				//	{
//				//		UE_LOGF(LogD3D12RHI, Warning, "(%ls) Resource state is D3D12_RESOURCE_STATE_SHADING_RATE_SOURCE but RHI does not support VRS.", InRHID3D12Texture == nullptr ? TEXT("Unknown") : *InRHID3D12Texture->GetName().GetPlainNameString());
//				//	}
//				//	bLogOnce = false;
//				//}
//#endif
//
//#if PLATFORM_SUPPORTS_VARIABLE_RATE_SHADING
//				State |= D3D12_RESOURCE_STATE_SHADING_RATE_SOURCE;
//#endif
			}

			// Should have at least one valid state
			//check(State != D3D12_RESOURCE_STATE_COMMON);

			return State;
		}
	}
	}
}

void StaticMeshComponent::InitFromFile(ID3D12GraphicsCommandList* pCommandList, ID3D12Device* pDevice, const char* filePath)
{
	// windows读取文件
	FILE* pFile = nullptr;
	errno_t error = fopen_s(&pFile, filePath, "rb");
	if (error == 0)
	{
		int tempCount = 0;
		// 顶点数量
		fread(&tempCount, 4, 1, pFile);
		m_vertexCount = tempCount;
		// 顶点数据
		m_vertexData = new ST_StaticMeshComponentVertexData[m_vertexCount];
		fread(m_vertexData, 1, sizeof(ST_StaticMeshComponentVertexData) * m_vertexCount, pFile);
		// vbo
		if (pCommandList && pDevice)
		{
			m_pVBO = D3D12Util::CreateBufferObject(
				pCommandList,
				pDevice,
				m_vertexData,
				GetVertexDataSize(),
				D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER
			);
			m_vboView.BufferLocation = m_pVBO->GetGPUVirtualAddress();
			m_vboView.SizeInBytes = GetVertexDataSize();
			m_vboView.StrideInBytes = OnceVertexDataSize();
		}
		// 索引数据
		while (!feof(pFile))
		{
			// 名字长度
			fread(&tempCount, 4, 1, pFile);
			if (feof(pFile))
			{
				break;
			}
			// 名字
			char name[256] = { 0 };
			fread(&name, 1, tempCount, pFile);
			// 索引数量
			fread(&tempCount, 4, 1, pFile);
			SubMesh* pSubMesh = new SubMesh;
			pSubMesh->m_indexCount = tempCount;
			// 索引数据
			unsigned int* indices = new unsigned int[tempCount];
			fread(indices, 1, sizeof(unsigned int) * tempCount, pFile);
			for (size_t i = 0; i < tempCount; i++)
			{
				pSubMesh->m_indices.emplace_back(indices[i]);
			}
			// ibo
			if (pCommandList && pDevice)
			{
				pSubMesh->m_pIBO = D3D12Util::CreateBufferObject(
					pCommandList,
					pDevice,
					indices,
					sizeof(unsigned int) * tempCount,
					D3D12_RESOURCE_STATE_INDEX_BUFFER
				);
				pSubMesh->m_iboView.BufferLocation = pSubMesh->m_pIBO->GetGPUVirtualAddress();
				pSubMesh->m_iboView.SizeInBytes = sizeof(unsigned int) * tempCount;
				pSubMesh->m_iboView.Format = DXGI_FORMAT_R32_UINT;
			}

			m_subMeshData.insert(std::pair<std::string, SubMesh*>(name, pSubMesh));

			delete[] indices;
		}
		// 关闭读取
		fclose(pFile);
	}


}

void StaticMeshComponent::SetVertexCount(int vertexCount)
{
	m_vertexCount = vertexCount;
	m_vertexData = new ST_StaticMeshComponentVertexData[vertexCount];
	memset(m_vertexData, 0, sizeof(ST_StaticMeshComponentVertexData) * vertexCount);
}

void StaticMeshComponent::SetVertexPosition(int index, float x, float y, float z, float w)
{
	m_vertexData[index].m_position[0] = x;
	m_vertexData[index].m_position[1] = y;
	m_vertexData[index].m_position[2] = z;
	m_vertexData[index].m_position[3] = w;
}

void StaticMeshComponent::SetVertexTexcoord(int index, float x, float y, float z, float w)
{
	m_vertexData[index].m_texcoord[0] = x;
	m_vertexData[index].m_texcoord[1] = y;
	m_vertexData[index].m_texcoord[2] = z;
	m_vertexData[index].m_texcoord[3] = w;
}

void StaticMeshComponent::SetVertexNormal(int index, float x, float y, float z, float w)
{
	m_vertexData[index].m_normal[0] = x;
	m_vertexData[index].m_normal[1] = y;
	m_vertexData[index].m_normal[2] = z;
	m_vertexData[index].m_normal[3] = w;
}

void StaticMeshComponent::SetVertexTangent(int index, float x, float y, float z, float w)
{
	m_vertexData[index].m_tangent[0] = x;
	m_vertexData[index].m_tangent[1] = y;
	m_vertexData[index].m_tangent[2] = z;
	m_vertexData[index].m_tangent[3] = w;
}

const int StaticMeshComponent::GetVertexDataSize() const
{
	return sizeof(ST_StaticMeshComponentVertexData) * m_vertexCount;
}

const int StaticMeshComponent::OnceVertexDataSize() const
{
	return sizeof(ST_StaticMeshComponentVertexData);
}

NAMESPACE_XYH_END
