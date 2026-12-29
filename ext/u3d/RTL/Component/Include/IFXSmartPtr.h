//***************************************************************************
//
//  Copyright (c) 2001 - 2006 Intel Corporation
//
//  Licensed under the Apache License, Version 2.0 (the "License");
//  you may not use this file except in compliance with the License.
//  You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
//  Unless required by applicable law or agreed to in writing, software
//  distributed under the License is distributed on an "AS IS" BASIS,
//  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
//  See the License for the specific language governing permissions and
//  limitations under the License.
//
//***************************************************************************

#ifndef IFXSmartPtr_H
#define IFXSmartPtr_H

#include "IFXAPI.h"
#include "IFXDataTypes.h"
#include "IFXGUID.h"
#include "IFXResult.h"

extern "C" IFXRESULT IFXAPI IFXCreateComponent(
	IFXREFCID	componentId,
	IFXREFIID	interfaceId,
	void**		ppInterface );

template <class T> class IFXSmartPtr;

class IFXCoreSmartPtr
{
public:
	IFXCoreSmartPtr() {}
	virtual ~IFXCoreSmartPtr() {}

	BOOL IFXAPI IsValid() const
	{
		return (m_pPtr != 0);
	}

	template <class S>
		IFXRESULT IFXAPI QI(IFXSmartPtr<S> &rPtr, IFXREFIID iid) const
	{
		void* vPtr = 0;

		IFXRESULT rc = ReCastTo(iid, vPtr);
		if(IFXSUCCESS(rc))
		{
			rPtr = (S*)vPtr;

			rPtr.DecRef();
		}

		return rc;
	}

protected:

	virtual IFXRESULT IFXAPI ReCastTo(const IFXGUID& guid, void*& rvPtr) const=0;

	void* m_pPtr;
};

template <class T> class IFXSmartPtr : public IFXCoreSmartPtr
{
public:

	IFXSmartPtr()
	{
		m_pPtr = 0;
	}

	IFXSmartPtr(T* pPtr)
	{
		if(pPtr)
		{
			pPtr->AddRef();
		}

		m_pPtr = pPtr;
	}

	IFXSmartPtr(const IFXSmartPtr<T> &rPtr)
	{
		if(rPtr.m_pPtr)
		{
			((T*)rPtr.m_pPtr)->AddRef();
		}

		m_pPtr = rPtr.m_pPtr;
	}

	~IFXSmartPtr()
	{
		if(IsValid())
		{
			((T*)m_pPtr)->Release();

			*static_cast<void * volatile *>(&m_pPtr) = NULL;
		}
	}

	T* IFXAPI operator->() const
	{
		return (T*)m_pPtr;
	}

	T* IFXAPI GetPointerNR() const
	{
		return (T*)m_pPtr;
	}

	T* IFXAPI GetPointerAR() const
	{
		if(IsValid())
		{
			((T*)m_pPtr)->AddRef();
		}

		return (T*)m_pPtr;
	}

	BOOL IFXAPI PointsTo(const T* pPtr) const
	{
		return m_pPtr == pPtr;
	}

	IFXSmartPtr<T>& IFXAPI operator=(T* pPtr)
	{
		if(pPtr)
		{
			pPtr->AddRef();
		}

		if(IsValid())
		{
			((T*)m_pPtr)->Release();
		}

		m_pPtr = pPtr;

		return *this;
	}

	IFXSmartPtr<T>& IFXAPI operator=(const IFXSmartPtr<T>& rPtr)
	{
		return operator=((T*)rPtr.m_pPtr);
	}

	BOOL IFXAPI operator==(const IFXSmartPtr<T>& rPtr) const
	{
		return operator==((T*)rPtr.m_pPtr);
	}

	BOOL IFXAPI operator==(const T* pPtr) const
	{
		return m_pPtr == (const void*)pPtr;
	}

	IFXRESULT IFXAPI Create(IFXREFCID impl, IFXREFIID iid)
	{
		T* pPtr = 0;

		IFXRESULT rc = IFXCreateComponent(impl, iid, (void**)&pPtr);

		if(IFXSUCCESS(rc))
		{
			if(IsValid())
			{
				((T*)m_pPtr)->Release();
			}

			m_pPtr = pPtr;
		}

		return rc;
	}

	U32 IFXAPI IncRef()
	{
		if(IsValid())
		{
			return ((T*)m_pPtr)->AddRef();
		}

		return 0;
	}

	U32 IFXAPI DecRef()
	{
		if(IsValid())
		{
			U32 rc = ((T*)m_pPtr)->Release();
			if(rc == 0)
			{
				m_pPtr = 0;
			}

			return rc;
		}

		return 0;
	}

	virtual IFXRESULT IFXAPI ReCastTo(const IFXGUID& guid, void*& rvPtr) const
	{
		if(!IsValid())
		{
			return IFX_E_INVALID_POINTER;
		}

		return ((T*)m_pPtr)->QueryInterface(guid, &rvPtr);
	}

	T** GetPPtr()
	{
		if(IsValid())
		{
			((T*)m_pPtr)->Release();
			m_pPtr = NULL;
		}
		return (T**)&m_pPtr;
	}
};

#endif
