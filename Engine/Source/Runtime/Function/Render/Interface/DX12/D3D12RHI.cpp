#include "D3D12RHI.h"
#include <Runtime/Function/Render/WindowSystem.h>
#include <Runtime/Core/Macro.h>
#include "D3D12Allocation.h"
#include "Windows/WindowsD3D12Submission.h"

#include "D3D12Util.h"

#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>

#include <wrl.h>
#include <dxcapi.h>

NAMESPACE_XYH_BEGIN

using Microsoft::WRL::ComPtr;

static ComPtr<IDxcUtils> s_dxcUtils;
static ComPtr<IDxcCompiler3> s_dxcCompiler;
static ComPtr<IDxcIncludeHandler> s_includeHandler;
static FILETIME GetShaderLastModifiedTime(const char* inFilePath)
{
	FILE* pFile = nullptr;
	errno_t err = fopen_s(&pFile, inFilePath, "rb");
	FILETIME fileTime = { 0 };
	if (err != 0)
	{
		return fileTime;
	}
	fseek(pFile, 0, SEEK_END);
	long fileSize = ftell(pFile);
	if (fileSize < 8)
	{
		return fileTime;
	}
	fseek(pFile, 0, SEEK_SET);
	fread(&fileTime, sizeof(fileTime), 1, pFile);
	fclose(pFile);
	return fileTime;
}

bool InitDXC()
{
	if (s_dxcUtils && s_dxcCompiler)
	{
		return true; // 已初始化
	}

	HRESULT hr = DxcCreateInstance(CLSID_DxcUtils, IID_PPV_ARGS(&s_dxcUtils));
	if (FAILED(hr)) return false;

	hr = DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&s_dxcCompiler));
	if (FAILED(hr)) return false;

	hr = s_dxcUtils->CreateDefaultIncludeHandler(&s_includeHandler);
	if (FAILED(hr)) return false;

	return true;
}

D3D12RHI* D3D12RHI::s_singleD3DRHI = nullptr;

void D3D12RHI::Initialize(ST_RHIInitInfo initInfo)
{
	s_singleD3DRHI = this;

	m_pGLFWwindow = initInfo.m_pWindowSystem->GetWindow();	// 获取窗口
	std::array<int, 2> windowSize = initInfo.m_pWindowSystem->GetWindowSize(); // 获取窗口大小
	m_viewport = { 0.0f, 0.0f, static_cast<float>(windowSize[0]), static_cast<float>(windowSize[1]), 0.0f, 1.0f }; // 设置视口大小
	m_scissor = { { 0, 0 }, { (uint32_t)windowSize[0], (uint32_t)windowSize[1] } }; // 设置裁剪区域大小

	// 获取 调试层接口
#ifdef _DEBUG
	ID3D12Debug* pDebugController = nullptr;
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&pDebugController))))
	{
		pDebugController->EnableDebugLayer();	// 启用调试层
		m_dxgiFactoryFlag |= DXGI_CREATE_FACTORY_DEBUG;
	}
#endif // _DEBUG

	CreateDXGIFactory();	// 创建DXGI

	CreateDevice();		// 获取adapter 和 创建设备

	m_chosenAdapter = std::make_shared<D3D12Adapter>();
	m_chosenAdapter->CreateRootDevice();

	CreateCommandQueue();	// 创建命令队列

	CreateSwapChain();	// 创建交换链

	D3D12_CLEAR_VALUE clearValue{};
	clearValue.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	clearValue.DepthStencil.Depth = 1.0f;
	clearValue.DepthStencil.Stencil = 0;
	D3D12Util::CreateResource(
		m_pDepthStencilRenderTarget,
		m_chosenAdapter->GetD3DDevice(),
		D3D12_HEAP_TYPE_DEFAULT,
		D3D12_RESOURCE_DIMENSION_TEXTURE2D,
		(UINT)m_viewport.m_width,
		(UINT)m_viewport.m_height,
		0,
		DXGI_FORMAT_D24_UNORM_S8_UINT,
		1,
		D3D12_TEXTURE_LAYOUT_UNKNOWN,
		D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL,
		D3D12_RESOURCE_STATE_DEPTH_WRITE,
		&clearValue);

	D3D12_DESCRIPTOR_HEAP_DESC descriptorHeapDescRTV{};
	descriptorHeapDescRTV.NumDescriptors = s_maxFramesInFlight;
	descriptorHeapDescRTV.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	m_chosenAdapter->GetD3DDevice()->CreateDescriptorHeap(&descriptorHeapDescRTV, IID_PPV_ARGS(&m_pRTVHeap));
	m_rtvDescriptorSize = m_chosenAdapter->GetD3DDevice()->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

	D3D12_DESCRIPTOR_HEAP_DESC descriptorHeapDescDSV{};
	descriptorHeapDescDSV.NumDescriptors = 1;
	descriptorHeapDescDSV.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
	m_chosenAdapter->GetD3DDevice()->CreateDescriptorHeap(&descriptorHeapDescDSV, IID_PPV_ARGS(&m_pDSVHeap));
	m_dsvDescriptorSize = m_chosenAdapter->GetD3DDevice()->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);

	D3D12_CPU_DESCRIPTOR_HANDLE rtvHeapStart = m_pRTVHeap->GetCPUDescriptorHandleForHeapStart();
	for (size_t i = 0; i < s_maxFramesInFlight; i++)
	{
		m_pSwapChain->GetBuffer(i, IID_PPV_ARGS(&m_pColorRenderTarget[i]));
		D3D12_CPU_DESCRIPTOR_HANDLE rtvPointer;
		rtvPointer.ptr = rtvHeapStart.ptr + i * m_rtvDescriptorSize;
		m_pDevice->CreateRenderTargetView(m_pColorRenderTarget[i], nullptr, rtvPointer);
	}
	m_currentRenderTargetIndex = m_pSwapChain->GetCurrentBackBufferIndex();	// 获取当前渲染目标的索引

	D3D12_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depthStencilViewDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
	m_pDevice->CreateDepthStencilView(m_pDepthStencilRenderTarget, &depthStencilViewDesc, m_pDSVHeap->GetCPUDescriptorHandleForHeapStart());

	m_pDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_pCommandAllocator));
	m_pDevice->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_pCommandAllocator, nullptr, IID_PPV_ARGS(&m_pGraphicsCommandList));

	m_pDevice->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_pFence));
	m_fenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
}

D3D12RHI::~D3D12RHI()
{
}

void D3D12RHI::CreateSwapChain()
{
	DXGI_SWAP_CHAIN_DESC desc{};
	desc.BufferCount = s_maxFramesInFlight;	// 缓冲数量
	desc.BufferDesc = {};
	desc.BufferDesc.Width = m_viewport.m_width;
	desc.BufferDesc.Height = m_viewport.m_height;
	desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.OutputWindow = glfwGetWin32Window(m_pGLFWwindow);
	desc.SampleDesc.Count = 1;
	desc.Windowed = true;
	desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	IDXGISwapChain* pSwapChain = nullptr;
	HRESULT hResult = m_chosenAdapter->GetDXGIFactory4()->CreateSwapChain(m_pCommandQueue, &desc, &pSwapChain);
	m_pSwapChain = static_cast<IDXGISwapChain3*>(pSwapChain);
	if (FAILED(hResult) || nullptr == m_pSwapChain)
	{
		LOG_ERROR("create swap chain failed");
	}
}

void D3D12RHI::WaitForFences()
{
	WaitForCompletionOfCommandList();
}

void D3D12RHI::ResetCommandPool()
{
	m_pCommandAllocator->Reset();
	m_pGraphicsCommandList->Reset(m_pCommandAllocator, nullptr);
}

ST_RHISwapChainDesc D3D12RHI::GetSwapchainInfo()
{
	ST_RHISwapChainDesc desc;
	desc.m_pViewport = &m_viewport;
	desc.m_pScissor = &m_scissor;
	return desc;
}

uint8_t D3D12RHI::GetCurrentFrameIndex() const
{
	return m_currentRenderTargetIndex;
}

void D3D12RHI::SubmitRendering(std::function<void()> passUpdateAfterRecreateSwapchain)
{
	EndCommandList();

	m_pSwapChain->Present(0, 0);
}

D3D12RHI::ST_CreateBufferInternalResult D3D12RHI::CreateBufferInternal(const RHIBufferCreateDesc& createDesc, bool bHasInitialData)
{
	D3D12_RESOURCE_DESC desc{};
	uint32_t aligment{};
	D3D12Buffer::GetResourceDescAndAlignment(createDesc, desc, aligment);

	ED3D12ResourceStateMode stateMode = EnumHasAllFlags(createDesc.m_usage, EBufferUsageFlags::AccelerationStructure)
		? ED3D12ResourceStateMode::SingleState
		: ED3D12ResourceStateMode::Default;

	const bool bIsDynamic = EnumHasAnyFlags(createDesc.m_usage, EBufferUsageFlags::AnyDynamic);

	const D3D12_HEAP_TYPE heapType = bIsDynamic ? D3D12_HEAP_TYPE_UPLOAD : D3D12_HEAP_TYPE_DEFAULT;
	const D3D12Resource::FD3D12ResourceTypeHelper Type(desc, heapType);

	// Does this resource support tracking?
	const bool bSupportResourceStateTracking = false/*!bIsDynamic && FD3D12DefaultBufferAllocator::IsPlacedResource(Desc.Flags, StateMode, Alignment) && Type.bWritable*/;

	const ED3D12Access DesiredD3D12Access = bSupportResourceStateTracking 
		? Type.GetOptimalInitialD3D12Access(ConvertToD3D12Access(createDesc.m_initialState), false)
		: D3D12DefaultBufferAllocator::GetDefaultInitialD3D12Access(heapType, createDesc.m_usage, stateMode);

	// Setup the state at which the resource needs to be created - copy dest only supported for placed resources
	const ED3D12Access CreatED3D12Access = (bHasInitialData && bSupportResourceStateTracking) ? ED3D12Access::CopyDest : DesiredD3D12Access;

	D3D12Buffer* buffer = CreateRHIBuffer(
		desc,
		aligment,
		createDesc,
		stateMode,
		CreatED3D12Access
	);

	return ST_CreateBufferInternalResult{ buffer, DesiredD3D12Access };
}

D3D12Buffer* D3D12RHI::CreateRHIBuffer(
	const D3D12_RESOURCE_DESC& Desc, 
	uint32_t Alignment, 
	const RHIBufferCreateDesc& CreateDesc, 
	ED3D12ResourceStateMode InResourceStateMode, 
	ED3D12Access InCreateD3D12Access, 
	bool bKeepUnlocked)
{
	D3D12Buffer* BufferOut = new D3D12Buffer(CreateDesc);
	BufferOut->m_bufferAlignment = Alignment;

	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;	// 内存放的位置

	if (EnumHasAnyFlags(CreateDesc.m_usage, EBufferUsageFlags::AnyDynamic))
	{
		heapProperties.Type = D3D12_HEAP_TYPE_UPLOAD;	// cpu gpu
	}

	const D3D12_RESOURCE_STATES InitialState = D3D12Util::GetD3D12ResourceState(InCreateD3D12Access);

	ID3D12Resource* resource = nullptr;
	D3D12Util::CreateCommittedResource(
		m_pDevice,
		resource,
		heapProperties,
		Desc,
		InitialState,
		nullptr
	);
	BufferOut->m_resource = resource;
	BufferOut->m_state = InitialState;
	return BufferOut;
}

ID3D12RootSignature* D3D12RHI::CreateRootSignature(D3D12_ROOT_SIGNATURE_DESC inRootSignatureDesc)
{
	ID3DBlob* signature;
	HRESULT hResult = D3D12SerializeRootSignature(&inRootSignatureDesc, D3D_ROOT_SIGNATURE_VERSION_1, &signature, nullptr);
	if (FAILED(hResult))
	{
		HRESULT errorReason = m_pDevice->GetDeviceRemovedReason();
		//std::wstring errorMsg = GetErrorDescription(errorReason);
		//throw std::runtime_error((char*)errorMsg.c_str());
	}

	ID3D12RootSignature* rootSignature = nullptr;
	hResult = m_pDevice->CreateRootSignature(0, signature->GetBufferPointer(), signature->GetBufferSize(), IID_PPV_ARGS(&rootSignature));
	if (FAILED(hResult))
	{
		signature->Release();
	}
	signature->Release();
	return rootSignature;
}

D3D12ShaderData D3D12RHI::CreateShaderFromFileSM6(LPCTSTR inShaderFilePath, LPCTSTR inMainFunctionName, LPCTSTR inTarget)
{
	if (!s_dxcUtils || !s_dxcCompiler || !s_includeHandler) {
		if (!InitDXC()) {
			throw std::runtime_error("Failed to initialize DXC compiler");
		}
	}
	WIN32_FILE_ATTRIBUTE_DATA fileAttrData = { 0 };
	if (!GetFileAttributesEx(inShaderFilePath, GetFileExInfoStandard, &fileAttrData))
	{
		throw std::runtime_error("CreateShaderFromFileSM6 failed cannot find shader");
	}
	FILETIME lastModifiedTime = fileAttrData.ftLastWriteTime;
	char shaderFilePath[256] = { 0 };
	WideCharToMultiByte(CP_ACP, 0, inShaderFilePath, -1, shaderFilePath, 256, NULL, NULL);
	char shaderModel[256] = { 0 };
	WideCharToMultiByte(CP_ACP, 0, inTarget, -1, shaderModel, 256, NULL, NULL);
	strcat_s(shaderFilePath, 256, ".");
	strcat_s(shaderFilePath, 256, shaderModel);
	strcat_s(shaderFilePath, 256, ".bytecode");
	FILETIME fileTime = GetShaderLastModifiedTime(shaderFilePath);
	if (lastModifiedTime.dwHighDateTime == fileTime.dwHighDateTime && lastModifiedTime.dwLowDateTime == fileTime.dwLowDateTime) {
		//use cached shader code
		D3D12_SHADER_BYTECODE shaderByteCode = {};
		FILE* pCacheShaderFile = nullptr;
		errno_t err = fopen_s(&pCacheShaderFile, shaderFilePath, "rb");
		FILETIME fileTime = { 0 };
		if (err == 0) {
			if (pCacheShaderFile != nullptr) {
				fread(&fileTime, sizeof(fileTime), 1, pCacheShaderFile);
				int shaderCodeBufferSize = 0;
				fread(&shaderCodeBufferSize, sizeof(shaderCodeBufferSize), 1, pCacheShaderFile);
				unsigned char* shaderByteCodeContent = new unsigned char[shaderCodeBufferSize];
				fread(shaderByteCodeContent, 1, shaderCodeBufferSize, pCacheShaderFile);
				fclose(pCacheShaderFile);
				shaderByteCode.pShaderBytecode = shaderByteCodeContent;
				shaderByteCode.BytecodeLength = shaderCodeBufferSize;

				D3D12ShaderData shaderData;
				shaderData.m_code.resize(shaderCodeBufferSize);
				std::memcpy(shaderData.m_code.data(), shaderByteCodeContent, shaderCodeBufferSize);
				return shaderData;
			}
		}
	}
	ComPtr<IDxcBlobEncoding> sourceBlob;
	HRESULT hr = s_dxcUtils->LoadFile(inShaderFilePath, nullptr, &sourceBlob);
	if (FAILED(hr)) {
		throw std::runtime_error("Failed to load shader file: ");
	}
	std::wstring fileName;
	{
		int filePathLen = lstrlen(inShaderFilePath);
		int lastSlashPos = filePathLen;
		for (int i = int(filePathLen - 1); i >= 0; i--) {
			if (inShaderFilePath[i] == L'/') {
				lastSlashPos = i;
				break;
			}
		}
		if (lastSlashPos == 0) {
			fileName = inShaderFilePath;
		}
		else {
			TCHAR szTemp[256] = { 0 };
			lstrcpy(szTemp, inShaderFilePath + lastSlashPos + 1);
			fileName = szTemp;
		}
	}
	std::vector<LPCWSTR> args;
	args.push_back(L"-T");
	args.push_back(inTarget);
	args.push_back(L"-E");
	args.push_back(inMainFunctionName);
	args.push_back(L"-Zi");
	args.push_back(L"/Zpr");
	args.push_back(L"-Qembed_debug");
	args.push_back(L"-O3");
	args.push_back(L"-WX");
	args.push_back(fileName.c_str());
	DxcBuffer sourceBuffer{};
	sourceBuffer.Ptr = sourceBlob->GetBufferPointer();
	sourceBuffer.Size = sourceBlob->GetBufferSize();
	sourceBuffer.Encoding = DXC_CP_UTF8;
	ComPtr<IDxcResult> compileResult;
	printf("compile shader [%s]\n", shaderFilePath);
	hr = s_dxcCompiler->Compile(
		&sourceBuffer,
		args.data(),
		(UINT)args.size(),
		s_includeHandler.Get(),
		IID_PPV_ARGS(&compileResult)
	);
	ComPtr<IDxcBlobUtf8> errorBlob;
	ComPtr<IDxcBlobWide> outputBlob;
	compileResult->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errorBlob), &outputBlob);
	if (errorBlob && errorBlob->GetStringLength() > 0) {
		std::string errorMsg = "Shader compilation failed: ";
		errorMsg += errorBlob->GetStringPointer();
		throw std::runtime_error(errorMsg);
	}
	if (FAILED(hr)) {
		throw std::runtime_error("DXC compilation failed with HRESULT: " + std::to_string(hr));
	}
	ComPtr<IDxcBlob> shaderBlob;
	hr = compileResult->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&shaderBlob), &outputBlob);
	if (FAILED(hr)) {
		throw std::runtime_error("Failed to get shader bytecode");
	}
	D3D12_SHADER_BYTECODE shaderByteCode = {
		shaderBlob->GetBufferPointer(),
		shaderBlob->GetBufferSize()
	};
	shaderBlob.Detach();
	{
		//write to cache files
		FILE* pCacheShaderFile = nullptr;
		errno_t err = fopen_s(&pCacheShaderFile, shaderFilePath, "wb");
		FILETIME fileTime = { 0 };
		if (err == 0) {
			if (pCacheShaderFile != nullptr) {
				fwrite(&lastModifiedTime, sizeof(lastModifiedTime), 1, pCacheShaderFile);
				int shaderCodeBufferSize = shaderByteCode.BytecodeLength;
				fwrite(&shaderCodeBufferSize, sizeof(shaderCodeBufferSize), 1, pCacheShaderFile);
				fwrite(shaderByteCode.pShaderBytecode, 1, shaderCodeBufferSize, pCacheShaderFile);
				fclose(pCacheShaderFile);
			}
		}
	}

	D3D12ShaderData shaderData;
	shaderData.m_code.resize(shaderBlob->GetBufferSize());
	std::memcpy(shaderData.m_code.data(), shaderBlob->GetBufferPointer(), shaderBlob->GetBufferSize());
	return shaderData;
}

D3D12_CPU_DESCRIPTOR_HANDLE D3D12RHI::GetCPUDescriptorHandle(int inBlockIndex, int inParameterIndex) const
{
	D3D12_CPU_DESCRIPTOR_HANDLE cpuDescriptorHandle = m_globalResourceHeap->GetCPUDescriptorHandleForHeapStart();
	cpuDescriptorHandle.ptr += m_pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV) * (32 * inBlockIndex + inParameterIndex);
	return cpuDescriptorHandle;
}

void D3D12RHI::CreateDXGIFactory()
{
	// 创建DXGI
	HRESULT hResult = CreateDXGIFactory2(m_dxgiFactoryFlag, IID_PPV_ARGS(&m_dxgiFactory));
	if (FAILED(hResult))
	{
		LOG_ERROR("create dxgi factory failed!");
		return;
	}
}

void D3D12RHI::CreateDevice()
{
	HRESULT hResult;
	// 获取设备
	int adapterIndex = 0;
	bool adapterFound = false;
	// 遍历显卡接口
	while (m_dxgiFactory->EnumAdapters1(adapterIndex, &m_pAdapter) != DXGI_ERROR_NOT_FOUND)
	{
		DXGI_ADAPTER_DESC1 desc{};
		m_pAdapter->GetDesc1(&desc);
		// 跳过软渲染
		if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
		{
			continue;
		}

		// 查找设备（大于11版本才有compute shader）
		hResult = D3D12CreateDevice(m_pAdapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), nullptr);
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
		return;
	}

	hResult = D3D12CreateDevice(m_pAdapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_pDevice));
	if (FAILED(hResult))
	{
		LOG_ERROR("create device failed!");
		return;
	}
}

void D3D12RHI::CreateCommandQueue()
{
	D3D12_COMMAND_QUEUE_DESC desc{};
	HRESULT hResult = m_chosenAdapter->GetD3DDevice()->CreateCommandQueue(&desc, IID_PPV_ARGS(&m_pCommandQueue));
	if (FAILED(hResult))
	{
		LOG_ERROR("create command queue failed!");
	}
}

void D3D12RHI::WaitForCompletionOfCommandList()
{
	if (m_pFence->GetCompletedValue() < m_fenceValue)	// 等待上一帧指令执行完成
	{
		m_pFence->SetEventOnCompletion(m_fenceValue, m_fenceEvent);
		WaitForSingleObject(m_fenceEvent, INFINITE);
	}

	m_currentRenderTargetIndex = m_pSwapChain->GetCurrentBackBufferIndex();
}

void D3D12RHI::EndCommandList()
{
	m_pGraphicsCommandList->Close();
	std::array<ID3D12CommandList*, 1> pCommandLists = { m_pGraphicsCommandList };
	m_pCommandQueue->ExecuteCommandLists(pCommandLists.size(), pCommandLists.data());

	m_fenceValue += 1;
	m_pCommandQueue->Signal(m_pFence, m_fenceValue);
}

ID3D12PipelineState* D3D12RHI::CreatePSO(ID3D12RootSignature* pRootSignature, D3D12_SHADER_BYTECODE VSByteCode, D3D12_SHADER_BYTECODE PSByteCode, D3D12_SHADER_BYTECODE GSByteCode)
{
	const size_t elementSize = 4u;
	D3D12_INPUT_ELEMENT_DESC vertexDataElementDesc[elementSize] = {
		{"POSITIONT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		{"TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, sizeof(float) * 4, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		{"NORMAL", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, sizeof(float) * 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		{"TANGENT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, sizeof(float) * 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
	};

	D3D12_INPUT_LAYOUT_DESC vertexDataLayoutDesc{};
	vertexDataLayoutDesc.NumElements = elementSize;
	vertexDataLayoutDesc.pInputElementDescs = vertexDataElementDesc;

	D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
	psoDesc.pRootSignature = pRootSignature;
	psoDesc.VS = VSByteCode;
	psoDesc.GS = GSByteCode;
	psoDesc.PS = PSByteCode;
	psoDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
	psoDesc.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
	psoDesc.SampleDesc.Count = 1;
	psoDesc.SampleDesc.Quality = 0;
	psoDesc.SampleMask = 0xffffffff;
	psoDesc.InputLayout = vertexDataLayoutDesc;
	psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

	psoDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
	psoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
	psoDesc.RasterizerState.FrontCounterClockwise = false;
	psoDesc.RasterizerState.DepthBias = D3D12_DEFAULT_DEPTH_BIAS;
	psoDesc.RasterizerState.DepthClipEnable = TRUE;

	psoDesc.DepthStencilState.DepthEnable = true;
	psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
	psoDesc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;

	psoDesc.BlendState = { 0 };
	D3D12_RENDER_TARGET_BLEND_DESC rtBlendDesc{
		TRUE,
		FALSE,
		D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_INV_SRC_ALPHA, D3D12_BLEND_OP_ADD,
		D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_INV_SRC_ALPHA, D3D12_BLEND_OP_ADD,
		D3D12_LOGIC_OP_NOOP,
		D3D12_COLOR_WRITE_ENABLE_ALL,
	};
	for (size_t i = 0; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
	{
		psoDesc.BlendState.RenderTarget[i] = rtBlendDesc;
	}
	psoDesc.NumRenderTargets = 1;

	ID3D12PipelineState* pPSO = nullptr;
	HRESULT hResult = m_pDevice->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pPSO));
	if (FAILED(hResult))
	{
		return nullptr;
	}
	return pPSO;
}

ID3D12Resource* D3D12RHI::CreateTexture2D(UINT width, UINT height, void* pData)
{
	ID3D12Resource* pTexture2DResource = nullptr;
	D3D12Util::CreateResource(
		pTexture2DResource,
		m_pDevice,
		D3D12_HEAP_TYPE_DEFAULT,
		D3D12_RESOURCE_DIMENSION_TEXTURE2D,
		width,
		height,
		1,
		DXGI_FORMAT_R8G8B8A8_UNORM,
		1,
		D3D12_TEXTURE_LAYOUT_UNKNOWN,
		D3D12_RESOURCE_FLAG_NONE,
		D3D12_RESOURCE_STATE_COMMON,
		nullptr
	);

	D3D12_RESOURCE_DESC desc = pTexture2DResource->GetDesc();
	D3D12_PLACED_SUBRESOURCE_FOOTPRINT subresourceFootprint;
	UINT numRows = 0;
	UINT64 rowSizeInBytes = 0;
	UINT64 textureUploadBufferSize;
	m_pDevice->GetCopyableFootprints(&desc, 0, 1, 0, &subresourceFootprint, &numRows, &rowSizeInBytes, &textureUploadBufferSize);

	ID3D12Resource* pTempBufferResource = nullptr;
	D3D12Util::CreateResource(
		pTempBufferResource,
		m_pDevice,
		D3D12_HEAP_TYPE_UPLOAD,
		D3D12_RESOURCE_DIMENSION_BUFFER,
		textureUploadBufferSize,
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
	pTempBufferResource->Map(0, nullptr, reinterpret_cast<void**>(&pWriteData));
	BYTE* pDst = reinterpret_cast<BYTE*>(pWriteData + subresourceFootprint.Offset);
	BYTE* pSrcData = reinterpret_cast<BYTE*>(pData);
	for (UINT i = 0; i < numRows; ++i)
	{
		memcpy(pDst + subresourceFootprint.Footprint.RowPitch * i, pSrcData + rowSizeInBytes * i, rowSizeInBytes);
	}
	pTempBufferResource->Unmap(0, nullptr);

	// 拷贝texture
	D3D12_TEXTURE_COPY_LOCATION dst{};
	dst.pResource = pTexture2DResource;
	dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
	dst.SubresourceIndex = 0;

	D3D12_TEXTURE_COPY_LOCATION src{};
	src.pResource = pTempBufferResource;
	src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
	src.PlacedFootprint = subresourceFootprint;

	m_pGraphicsCommandList->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);

	D3D12_RESOURCE_BARRIER barrier = D3D12Util::InitResourceBarrier(pTexture2DResource, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	m_pGraphicsCommandList->ResourceBarrier(1, &barrier);

	return pTexture2DResource;
}

ST_RHIBufferInitializer D3D12RHI::RHICreateBufferInitializer(const RHIBufferCreateDesc& CreateDesc)
{
	const bool bCreateAsCopyDest = (CreateDesc.m_initAction != ERHIBufferInitAction::Default);
	ST_CreateBufferInternalResult CreateResult = CreateBufferInternal(CreateDesc, bCreateAsCopyDest);
	ST_RHIBufferInitializer Initializer;
	Initializer.buffer = CreateResult.buffer;
	return Initializer;
}

ST_RHITextureInitializer D3D12RHI::RHICreateTextureInitializer(const ST_RHITextureCreateDesc& CreateDesc)
{
	return ST_RHITextureInitializer();
}

D3D12CommandContext* D3D12RHI::CreateCommandContext(D3D12Device* inParentDevice, ED3D12QueueType inQueueType, bool inIsDefaultContext)
{
	return new D3D12CommandContext(inParentDevice, inQueueType, inIsDefaultContext);
}

void D3D12RHI::SubmitPayloads(std::vector<D3D12Payload*>&& Payloads)
{
}

D3D12Texture* D3D12RHI::Init2DRTImage(
	UINT64 inWidth, 
	UINT64 inHeight, 
	UINT64 inAlignment, 
	DXGI_FORMAT inFormat, 
	DXGI_FORMAT inSRVFormat, 
	DXGI_FORMAT inRTVFormat, 
	D3D12_RESOURCE_FLAGS inFlags, 
	D3D12_CLEAR_VALUE inClearValue, 
	int inMipLevelCount)
{
	D3D12_HEAP_PROPERTIES heapProperties = {};
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;//gpu

	D3D12_RESOURCE_DESC Desc = {};
	Desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	Desc.Alignment = inAlignment;
	Desc.Width = inWidth;
	Desc.Height = inHeight;
	Desc.DepthOrArraySize = 1;
	Desc.MipLevels = inMipLevelCount;
	Desc.Format = inFormat;
	Desc.SampleDesc.Count = 1;
	Desc.SampleDesc.Quality = 0;
	Desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
	Desc.Flags = inFlags;

	ID3D12Resource* resource = nullptr;
	D3D12Util::CreateCommittedResource(
		m_pDevice,
		resource,
		heapProperties,
		Desc,
		D3D12_RESOURCE_STATE_GENERIC_READ,
		((inFlags & D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET) || (inFlags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL)) ? &inClearValue : nullptr
	);

	D3D12Texture* texture = new D3D12Texture();
	texture->m_bIsRT = true;
	texture->m_format = inFormat;
	texture->m_SRVFormat = inSRVFormat;
	texture->m_RTVFormat = inRTVFormat;
	texture->m_clearValue = inClearValue;
	texture->m_resourceDimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	texture->SetSRV2DDesc(inSRVFormat);
	texture->SetRW2DDesc(inRTVFormat);
	texture->m_underlyingResource = resource;
	return texture;
}

void D3D12RHI::UploadDataToGPUBuffer(RHIBuffer* inTargetGPUBuffer, const unsigned char* inData, size_t inDataSize)
{
	D3D12Buffer* d3d12Buffer = static_cast<D3D12Buffer*>(inTargetGPUBuffer);
	D3D12_RESOURCE_DESC d3d12ResourceDesc = d3d12Buffer->m_resource->GetDesc();
	d3d12ResourceDesc.Flags = D3D12_RESOURCE_FLAG_NONE;
	UINT64 memorySizeUsed = 0;
	UINT64 rowSizeInBytes = 0;
	UINT rowUsed = 0;
	D3D12_PLACED_SUBRESOURCE_FOOTPRINT subresourceFootprint;
	m_pDevice->GetCopyableFootprints(&d3d12ResourceDesc, 0, 1, 0, &subresourceFootprint, &rowUsed, &rowSizeInBytes, &memorySizeUsed);
	// 3 x 4 x 4 = 48bytes,32bytes,24bytes + 24bytes
	ID3D12Resource* tempBufferObject = nullptr;
	D3D12_HEAP_PROPERTIES d3dHeapProperties = {};
	d3dHeapProperties.Type = D3D12_HEAP_TYPE_UPLOAD;
	m_pDevice->CreateCommittedResource(
		&d3dHeapProperties,
		D3D12_HEAP_FLAG_NONE,
		&d3d12ResourceDesc,
		D3D12_RESOURCE_STATE_GENERIC_READ,
		nullptr,
		IID_PPV_ARGS(&tempBufferObject)
	);
	BYTE* pData;
	tempBufferObject->Map(0, nullptr, reinterpret_cast<void**>(&pData));
	BYTE* pDstTempBuffer = reinterpret_cast<BYTE*>(pData + subresourceFootprint.Offset);
	const BYTE* pSrcData = reinterpret_cast<const BYTE*>(inData);
	size_t dataToCopy = rowSizeInBytes > inDataSize ? inDataSize : rowSizeInBytes;
	for (UINT i = 0; i < rowUsed; i++) {
		memcpy(pDstTempBuffer + subresourceFootprint.Footprint.RowPitch * i, pSrcData + rowSizeInBytes * i, dataToCopy);
	}
	tempBufferObject->Unmap(0, nullptr);
	D3D12_RESOURCE_BARRIER barrier = D3D12Util::InitResourceBarrier(d3d12Buffer->m_resource, d3d12Buffer->m_state, D3D12_RESOURCE_STATE_COPY_DEST);
	m_pGraphicsCommandList->ResourceBarrier(1, &barrier);
	m_pGraphicsCommandList->CopyBufferRegion(d3d12Buffer->m_resource, 0, tempBufferObject, 0, subresourceFootprint.Footprint.Width);
	barrier = D3D12Util::InitResourceBarrier(d3d12Buffer->m_resource, D3D12_RESOURCE_STATE_COPY_DEST, d3d12Buffer->m_state);
	m_pGraphicsCommandList->ResourceBarrier(1, &barrier);

	//tempBufferObject->Release();
}

void D3D12RHI::CreateShaderFromFile(LPCTSTR shaderFilePath, const char* mainFunctionName, const char* target, D3D12_SHADER_BYTECODE* pShader)
{
	ID3DBlob* pShaderBuffer = nullptr;
	ID3DBlob* pErrorBuffer = nullptr;
	HRESULT hResult = D3DCompileFromFile(shaderFilePath, nullptr, nullptr, mainFunctionName, target, D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION, 0, &pShaderBuffer, &pErrorBuffer);
	if (FAILED(hResult))
	{
		return;
	}
	pShader->pShaderBytecode = pShaderBuffer->GetBufferPointer();
	pShader->BytecodeLength = pShaderBuffer->GetBufferSize();
}

ID3D12RootSignature* D3D12RHI::InitRootSignature()
{
	const unsigned int parameterSize = 4u;
	D3D12_ROOT_PARAMETER parameters[parameterSize] = {};
	parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
	parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
	parameters[0].Constants.RegisterSpace = 0;
	parameters[0].Constants.ShaderRegister = 0;	// 对应shader中的 b0
	parameters[0].Constants.Num32BitValues = 4;	// 4个float

	parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	parameters[1].Descriptor.RegisterSpace = 0;
	parameters[1].Descriptor.ShaderRegister = 1;	// b1

	D3D12_DESCRIPTOR_RANGE descriptorRange[1];
	descriptorRange[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descriptorRange[0].RegisterSpace = 0;
	descriptorRange[0].BaseShaderRegister = 0;	// t0
	descriptorRange[0].NumDescriptors = 2;
	descriptorRange[0].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;
	parameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	parameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	parameters[2].DescriptorTable.NumDescriptorRanges = 1;
	parameters[2].DescriptorTable.pDescriptorRanges = descriptorRange;

	parameters[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
	parameters[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	parameters[3].Descriptor.RegisterSpace = 1;	// space1
	parameters[3].Descriptor.ShaderRegister = 0;	// t0

	D3D12_STATIC_SAMPLER_DESC samplerDesc[1];
	memset(samplerDesc, 0, sizeof(D3D12_STATIC_SAMPLER_DESC) * 1);
	samplerDesc[0].Filter = D3D12_FILTER_COMPARISON_MIN_MAG_MIP_LINEAR;
	samplerDesc[0].ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
	samplerDesc[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	samplerDesc[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	samplerDesc[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	samplerDesc[0].BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_BLACK;
	samplerDesc[0].MaxLOD = D3D12_FLOAT32_MAX;
	samplerDesc[0].RegisterSpace = 0;
	samplerDesc[0].ShaderRegister = 0;	// s0
	samplerDesc[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

	D3D12_ROOT_SIGNATURE_DESC rootSignatureDesc{};
	rootSignatureDesc.NumParameters = parameterSize;
	rootSignatureDesc.pParameters = parameters;
	rootSignatureDesc.NumStaticSamplers = 1;
	rootSignatureDesc.pStaticSamplers = samplerDesc;
	rootSignatureDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

	// 32bit constants 最多存储64个DWORD -> 64 * 4 = 256字节
	ID3DBlob* signature;
	HRESULT hResult = D3D12SerializeRootSignature(&rootSignatureDesc, D3D_ROOT_SIGNATURE_VERSION_1, &signature, nullptr);

	ID3D12RootSignature* pRootSignature;
	m_pDevice->CreateRootSignature(0, signature->GetBufferPointer(), signature->GetBufferSize(), IID_PPV_ARGS(&pRootSignature));

	return pRootSignature;
}

void D3D12RHI::BeginRenderToSwapChain(ID3D12GraphicsCommandList* pGraphicsCommandList)
{
	D3D12_RESOURCE_BARRIER barrier = D3D12Util::InitResourceBarrier(m_pColorRenderTarget[m_currentRenderTargetIndex], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
	pGraphicsCommandList->ResourceBarrier(1, &barrier);

	D3D12_CPU_DESCRIPTOR_HANDLE colorRenderTarget;
	D3D12_CPU_DESCRIPTOR_HANDLE depthStencilView;
	colorRenderTarget.ptr = m_pRTVHeap->GetCPUDescriptorHandleForHeapStart().ptr + m_currentRenderTargetIndex * m_rtvDescriptorSize;
	depthStencilView.ptr = m_pDSVHeap->GetCPUDescriptorHandleForHeapStart().ptr;
	pGraphicsCommandList->OMSetRenderTargets(1, &colorRenderTarget, FALSE, &depthStencilView);

	D3D12_VIEWPORT viewport = { 0.0f, 0.0f, 1280.0f, 720.0f };
	D3D12_RECT scissorRect = { 0.0f, 0.0f, 1280.0f, 720.0f };
	m_pGraphicsCommandList->RSSetViewports(1, &viewport);
	m_pGraphicsCommandList->RSSetScissorRects(1, &scissorRect);

	const float clearColor[] = { 0.0f, 0.0f, 0.0f, 1.0f };
	m_pGraphicsCommandList->ClearRenderTargetView(colorRenderTarget, clearColor, 0, nullptr);
	m_pGraphicsCommandList->ClearDepthStencilView(depthStencilView, D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 0, nullptr);
}

void D3D12RHI::EndRenderToSwapChain(ID3D12GraphicsCommandList* pGraphicsCommandList)
{
	D3D12_RESOURCE_BARRIER barrier = D3D12Util::InitResourceBarrier(m_pColorRenderTarget[m_currentRenderTargetIndex], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
	pGraphicsCommandList->ResourceBarrier(1, &barrier);
}

ID3D12GraphicsCommandList* D3D12RHI::GetGraphicsCommandList() const
{
	return m_pGraphicsCommandList;
}

ID3D12Device* D3D12RHI::GetDevice() const
{
	return m_pDevice;
}

NAMESPACE_XYH_END

