#pragma once
#include <Common.h>

NAMESPACE_XYH_BEGIN

template<typename ReferencedType>
class TRefCountPtr
{
	using ReferenceType = ReferencedType*;
public:
	inline TRefCountPtr() = default;

	TRefCountPtr(ReferencedType* inReference, bool bAddRef = true)
	{
		m_reference = inReference;
		if (m_reference && bAddRef)
		{
			m_reference->AddRef();
		}
	}

	TRefCountPtr(const TRefCountPtr& copy)
	{
		m_reference = copy.m_reference;
		if (m_reference)
		{
			m_reference->AddRef();
		}
	}

	template<typename CopyReferencedType>
	explicit TRefCountPtr(const TRefCountPtr<CopyReferencedType>& copy)
	{
		m_reference = static_cast<ReferencedType*>(copy.GetReference());
		if (m_reference)
		{
			m_reference->AddRef();
		}
	}

	inline TRefCountPtr(TRefCountPtr&& move)
	{
		m_reference = move.m_reference;
		move.m_reference = nullptr;
	}

	template<typename MoveReferencedType>
	explicit TRefCountPtr(TRefCountPtr<MoveReferencedType>&& move)
	{
		m_reference = static_cast<ReferencedType*>(move.GetReference());
		move.m_reference = nullptr;
	}

	~TRefCountPtr()
	{
		if (m_reference)
		{
			m_reference->Release();
		}
	}

public:
	TRefCountPtr& operator=(ReferencedType* inReference)
	{
		if (m_reference != inReference)
		{
			// Call AddRef before Release, in case the new reference is the same as the old reference.
			ReferencedType* oldReference = m_reference;
			m_reference = inReference;
			if (m_reference)
			{
				m_reference->AddRef();
			}
			if (oldReference)
			{
				oldReference->Release();
			}
		}
		return *this;
	}

	inline TRefCountPtr& operator=(const TRefCountPtr& inPtr)
	{
		return *this = inPtr.m_reference;
	}

	template<typename CopyReferencedType>
	inline TRefCountPtr& operator=(const TRefCountPtr<CopyReferencedType>& inPtr)
	{
		return *this = inPtr.GetReference();
	}

	TRefCountPtr& operator=(TRefCountPtr&& inPtr)
	{
		if (this != &inPtr)
		{
			ReferencedType* oldReference = m_reference;
			m_reference = inPtr.m_reference;
			inPtr.m_reference = nullptr;
			if (oldReference)
			{
				oldReference->Release();
			}
		}
		return *this;
	}

	template<typename MoveReferencedType>
	TRefCountPtr& operator=(TRefCountPtr<MoveReferencedType>&& inPtr)
	{
		// InPtr is a different type (or we would have called the other operator), so we need not test &InPtr != this
		ReferencedType* oldReference = m_reference;
		m_reference = inPtr.m_reference;
		inPtr.m_reference = nullptr;
		if (oldReference)
		{
			oldReference->Release();
		}
		return *this;
	}

	inline ReferencedType* operator->() const
	{
		return m_reference;
	}

	inline operator ReferenceType() const
	{
		return m_reference;
	}

public:
	inline bool operator==(const TRefCountPtr& B) const
	{
		return GetReference() == B.GetReference();
	}

	inline bool operator==(ReferencedType* B) const
	{
		return GetReference() == B;
	}

public:
	inline ReferencedType** GetInitReference()
	{
		*this = nullptr;
		return &m_reference;
	}

	inline ReferencedType* GetReference() const
	{
		return m_reference;
	}

	inline friend bool IsValidRef(const TRefCountPtr& inReference)
	{
		return inReference.m_reference != nullptr;
	}

	inline void SafeRelease()
	{
		*this = nullptr;
	}

	uint32_t GetRefCount()
	{
		uint32_t result = 0;
		if (m_reference)
		{
			result = m_reference->GetRefCount();
			assert(result > 0); // you should never have a zero ref count if there is a live ref counted pointer (*this is live)
		}
		return result;
	}

	inline void Swap(TRefCountPtr& inPtr) // this does not change the reference count, and so is faster
	{
		ReferencedType* oldReference = m_reference;
		m_reference = inPtr.m_reference;
		inPtr.m_reference = oldReference;
	}

	//void Serialize(FArchive& Ar)
	//{
	//	ReferenceType PtrReference = Reference;
	//	Ar << PtrReference;
	//	if (Ar.IsLoading())
	//	{
	//		*this = PtrReference;
	//	}
	//}

private:
	ReferencedType* m_reference = nullptr;

	template <typename OtherType>
	friend class TRefCountPtr;
};

NAMESPACE_XYH_END