#pragma once
#include <Common.h>
#include <array>
#include <Runtime/Core/Misc/EnumClassFlags.h>

NAMESPACE_XYH_BEGIN

enum class ERHIPipelineType : uint8_t
{
	Graphics = 1 << 0,
	AsyncCompute = 1 << 1,

	None = 0,
	All = Graphics | AsyncCompute,
	Num = 2
};
ENUM_CLASS_FLAGS(ERHIPipelineType)

inline constexpr uint32_t GetRHIPipelineIndex(ERHIPipelineType Pipeline)
{
	switch (Pipeline)
	{
	default:
	case ERHIPipelineType::Graphics:
		return 0;
	case ERHIPipelineType::AsyncCompute:
		return 1;
	}
}

inline constexpr uint32_t GetRHIPipelineCount()
{
	return uint32_t(ERHIPipelineType::Num);
}

template<typename ElementType>
class TRHIPipelineArray : public std::array<ElementType, GetRHIPipelineCount()>
{
public:

	inline ElementType& operator[](uint32_t Index)
	{
		return std::array<ElementType, GetRHIPipelineCount()>::operator[](Index);
	}

	inline const ElementType& operator[](uint32_t Index) const
	{
		return std::array<ElementType, GetRHIPipelineCount()>::operator[](Index);
	}

	inline ElementType& operator[](ERHIPipelineType Pipeline)
	{
		return std::array<ElementType, GetRHIPipelineCount()>::operator[](GetRHIPipelineIndex(Pipeline));
	}

	inline const ElementType& operator[](ERHIPipelineType Pipeline) const
	{
		return std::array<ElementType, GetRHIPipelineCount()>::operator[](GetRHIPipelineIndex(Pipeline));
	}
};

NAMESPACE_XYH_END