#pragma once
#include <cstdint>
#include <cassert>

// 命名空间宏
#define NAMESPACE_XYH_BEGIN \
namespace XYH \
{
#define NAMESPACE_XYH_END \
} // namespace XYH


// USE_VULKAN
// USE_D3D12
typedef uint32_t HeapId;
// USE_OPENGL