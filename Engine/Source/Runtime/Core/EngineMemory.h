#pragma once
#include <Common.h>
#include <cstring>

NAMESPACE_XYH_BEGIN

struct Memory
{
public:
	static void* Memmove(void* dest, void* src, size_t size)
	{
		return memmove(dest, src, size);
	}

	template<class T>
	static inline void MemZero(T& src)
	{
		memset(&src, 0, sizeof(T));
	}
};

NAMESPACE_XYH_END