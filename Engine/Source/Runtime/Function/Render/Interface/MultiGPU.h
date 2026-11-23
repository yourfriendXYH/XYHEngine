#pragma once
#include <Common.h>

NAMESPACE_XYH_BEGIN

struct RHIGPUMask
{
private:
	inline constexpr uint32_t GetMask() const
	{
		return 1;
	}

	inline explicit constexpr RHIGPUMask(uint32_t inGPUMask)
	{
		assert(inGPUMask == 1);
	}

public:
	inline constexpr RHIGPUMask()
		: RHIGPUMask(RHIGPUMask::GPU0())
	{
	}

	// GPUMask «∑Ò÷ÿµ˛
	inline constexpr bool Intersects(RHIGPUMask rhs) const
	{
		return (GetMask() & rhs.GetMask()) != 0;
	}

	inline static constexpr RHIGPUMask FromIndex(uint32_t GPUIndex)
	{
		return RHIGPUMask(1 << GPUIndex);
	}

	inline static constexpr RHIGPUMask GPU0()
	{
		return RHIGPUMask(1);
	}
};

NAMESPACE_XYH_END