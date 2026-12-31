#pragma once
#include <Common.h>
#include <vk_mem_alloc.h>
#include <vulkan/vulkan.h>
#include "Interface/RHIStruct.h"
#include "RenderPassBase.h"
#include "RenderCommon.h"
#include "RenderResource.h"
#include <d3d12.h>

NAMESPACE_XYH_BEGIN

enum
{
	_main_camera_pass_gbuffer_a = 0,
	_main_camera_pass_gbuffer_b = 1,
	_main_camera_pass_gbuffer_c = 2,
	_main_camera_pass_backup_buffer_odd = 3,
	_main_camera_pass_backup_buffer_even = 4,
	_main_camera_pass_post_process_buffer_odd = 5,
	_main_camera_pass_post_process_buffer_even = 6,
	_main_camera_pass_depth = 7,
	_main_camera_pass_swap_chain_image = 8,
	_main_camera_pass_custom_attachment_count = 5,
	_main_camera_pass_post_process_attachment_count = 2,
	_main_camera_pass_attachment_count = 9,
};

enum
{
	_main_camera_subpass_basepass = 0,
	_main_camera_subpass_deferred_lighting,
	_main_camera_subpass_forward_lighting,
	_main_camera_subpass_tone_mapping,
	_main_camera_subpass_color_grading,
	_main_camera_subpass_fxaa,
	_main_camera_subpass_ui,
	_main_camera_subpass_combine_ui,
	_main_camera_subpass_count
};

struct ST_VisibleNodes
{
	std::vector<ST_RenderMeshNode>* m_pDirectionalLightVisibleMeshNodes = nullptr;	// 平行光可见网格节点
	std::vector<ST_RenderMeshNode>* m_pPointLightsVisibleMeshNodes = nullptr;	// 点光源可见网格节点
	std::vector<ST_RenderMeshNode>* m_pMainCameraVisibleMeshNodes = nullptr;	// 主摄像机可见网格节点
	ST_RenderAxisNode* m_pAxisNode = nullptr;	// 坐标轴节点
};

// pass类型
enum class ERenderPassType
{
	ERPT_GRAPHICS,	// 图形
	ERPT_COMPUTE,	// 计算
};

struct BindingCB
{
	int m_bindingPoint;
	RHIBuffer* m_resource;
};

class D3D12Buffer;

struct BindingSRV
{
	int m_slotIndex;
	int m_bindingPoint;
	D3D12_SHADER_RESOURCE_VIEW_DESC m_SRVDesc;
	RHITexture* m_resource = nullptr;
};

struct BindingUAV
{
	int m_slotIndex;
	int m_bindingPoint;
	D3D12_UNORDERED_ACCESS_VIEW_DESC m_UAVDesc;
	RHITexture* m_resource = nullptr;
};

class RenderPass : public RenderPassBase
{
public:
	struct ST_FramebufferAttachment	// 帧缓冲区附件
	{
		RHIImage* m_pImage = nullptr;
		RHIDeviceMemory* m_pMemory = nullptr;
		RHIImageView* m_pView = nullptr;
		ERHIFormat m_format;
	};

	struct ST_Framebuffer	// 帧缓冲区
	{
		int m_width = 0;
		int m_height = 0;
		RHIFramebuffer* m_pFramebuffer = nullptr;
		RHIRenderPass* m_pRenderPass = nullptr;
		std::vector<ST_FramebufferAttachment> m_attachments;
	};

	struct ST_Descriptor	// 描述符
	{
		RHIDescriptorSetLayout* m_pDescriptorSetLayout = nullptr;	// 描述符集布局
		RHIDescriptorSet* m_pDescriptorSet = nullptr;	// 描述符集
	};

	struct ST_RenderPipelineBase	// 渲染管线
	{
		RHIPipelineLayout* m_pipelineLayout = nullptr;	// 管线布局
		RHIPipeline* m_pipeline = nullptr;	// 管线
	};

public:
	RenderPass() = default;

	RenderPass(std::shared_ptr<RHI> inRHI, ERenderPassType renderPassType, const char* name);

public:
	void Initialize(const ST_RenderPassInitInfo* initInfo) override;
	void PostInitialize() override;

	// OpenGL
	// 
	void Build(uint32_t width = 0, uint32_t height = 0);

	// 执行 绘制 或 计算
	void Execute(RHIBuffer* pIndirectBuffer = nullptr);

	virtual void Draw();

	virtual RHIRenderPass* GetRenderPass() const;
	virtual std::vector<RHIImageView*> GetFramebufferImageViews() const;	// 获取帧缓冲区图像视图列表
	virtual std::vector<RHIDescriptorSetLayout*> GetDescriptorSetLayouts() const;	// 获取描述符集布局列表

	// 设置图形着色器的文件路径
	void SetGraphicsShader(const char* vertexShaderPath, const char* fragmentShaderPath);
	// 设置计算着色器的文件路径
	void SetComputeShader(const char* computeShaderPath);
	// 给计算着色器 绑定 纹理数据
	void SetComputeImage(int binding, RHIImage* pImage, bool isOutputResource = false);
	// 设置SSBO
	void SetStorageBuffer(int binding, RHIBuffer* pBuffer, bool isOutputResource = false);
	// 设置UBO
	void SetUniformBuffer(int binding, RHIBuffer* pBuffer);
	// 
	void SetComputeDispatchArgs(int x, int y, int z);

	// D3D12
	void AddConstantBuffer(int inBinding, RHIBuffer* inBuffer, D3D12_SHADER_VISIBILITY inShaderVisibility = D3D12_SHADER_VISIBILITY_ALL, bool inUseRootParameter = false);

	void SetSRV2DResource(int inSlotIndex, int inBindingPoint, RHITexture* inResource, DXGI_FORMAT inFormat, D3D12_SHADER_VISIBILITY inShaderVisibility = D3D12_SHADER_VISIBILITY_ALL, int inMipLevels = 1, int inMostDetailMip = 0, bool inIsUpdate = false);

	void SetDSRT(RHITexture* inDSRT, D3D12_DSV_FLAGS inFlags = D3D12_DSV_FLAG_NONE);

	void SetColorRTCount(int inCount);

	void SetColorRT(int inIndex, RHITexture* inColorRT, D3D12_RENDER_TARGET_BLEND_DESC inRTBlendDesc = {
		FALSE,FALSE,
		D3D12_BLEND_ONE,D3D12_BLEND_ZERO,D3D12_BLEND_OP_ADD,
		D3D12_BLEND_ONE,D3D12_BLEND_ZERO,D3D12_BLEND_OP_ADD,
		D3D12_LOGIC_OP_NOOP,
		D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE});

	void InitRootSignature();

	void PreExecute();


public:
	ST_GlobalRenderResource* m_pGlobalRenderResource{ nullptr };

	std::vector<ST_Descriptor> m_descriptorInfos;	// 描述符列表
	std::vector<ST_RenderPipelineBase> m_renderPipelines;	// 渲染管线列表
	ST_Framebuffer m_framebuffer;	// 帧缓冲区

	static ST_VisibleNodes s_visibleNodes;	// 可见节点

	//ST_GlobalRenderResource* m_pGlobalRenderResource{ nullptr };

private:
	// pass类型
	ERenderPassType m_renderPassType;
	//
	std::string m_name;
	// 视口宽高
	uint32_t m_viewportWidth;
	uint32_t m_viewportHeight;

	// 着色器
	union
	{
		RHIShader* m_pGraphicsShader;
		RHIShader* m_pComputeShader = nullptr;
	};

	// 输入输出的纹理数据
	std::vector<ST_ImageResource*> m_inputTextures;
	std::vector<ST_ImageResource*> m_outputTextures;

	// 缓冲区数据
	std::vector<ST_BufferResource*> m_uniformBuffers;
	std::vector<ST_BufferResource*> m_inputBuffers;
	std::vector<ST_BufferResource*> m_outputBuffers;

	// 
	int m_dispatchX = 0;
	int m_dispatchY = 0;
	int m_dispatchZ = 0;
public:
	std::weak_ptr<RHI> m_rhi;

	std::vector<D3D12_ROOT_PARAMETER> m_rootParameterConfig;

	std::vector<BindingCB> m_rootConstantBuffers;

	std::vector<BindingSRV> m_SRVsVS, m_SRVsPS, m_SRVsAll;

	std::vector<BindingUAV> m_UAVsVS, m_UAVsPS, m_UAVsAll;

	std::vector<D3D12Buffer*> m_outputResources;
	
	RHITexture* m_DSRT;
	ID3D12DescriptorHeap* m_RTVDescriptorHeap;
	ID3D12DescriptorHeap* m_DSVDescriptorHeap;

	std::vector<D3D12_DESCRIPTOR_RANGE> m_descriptorTableConfigVS; 
	std::vector<D3D12_DESCRIPTOR_RANGE> m_descriptorTableConfigPS;
	std::vector<D3D12_DESCRIPTOR_RANGE> m_descriptorTableConfigAll;

	std::vector<D3D12_STATIC_SAMPLER_DESC> m_staticSamplerDescs;

	int m_descriptorBlockIndex = 0;

	ID3D12RootSignature* m_rootSignature;
	ID3D12PipelineState* m_PSO;

	std::vector<RHITexture*> m_RTs;
	std::vector<D3D12_RENDER_TARGET_BLEND_DESC> m_RTBlendDescs;
	std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> m_RTHandles;

	RHITexture* m_RT0 = nullptr;
	D3D12_RENDER_TARGET_BLEND_DESC m_RT0BlendDesc;

	D3D12_VIEWPORT m_viewport;
	D3D12_RECT m_scissor;
};

NAMESPACE_XYH_END