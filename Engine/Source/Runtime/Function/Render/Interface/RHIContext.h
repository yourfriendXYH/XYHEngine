#pragma once
#include <Common.h>

NAMESPACE_XYH_BEGIN

/** 能够执行计算（Compute）工作的上下文。可以是异步的，也可以在图形管线（gfx pipe）上执行计算。 */
class IRHIComputeContext
{
public:

	// 当 RHI 验证层被禁用时使用的快速实现。
	IRHIComputeContext& GetLowestLevelContext() { return *this; }

	IRHIComputeContext const& GetHighestLevelContext() const { return *this; }
	IRHIComputeContext& GetHighestLevelContext() { return *this; }
};

NAMESPACE_XYH_END