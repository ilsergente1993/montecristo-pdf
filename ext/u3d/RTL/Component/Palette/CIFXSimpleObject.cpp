//***************************************************************************
//
//  Copyright (c) 1999 - 2006 Intel Corporation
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
//
//  CIFXSimpleObject.cpp
//
//	DESCRIPTION
//
//	NOTES
//
//***************************************************************************
//*****************************************************************************
//	Includes
//*****************************************************************************
#include "CIFXSimpleObject.h"
#include "IFXCoreCIDs.h"

CIFXSimpleObject::CIFXSimpleObject()
{

	m_uRefCount = 0;
}

CIFXSimpleObject::~CIFXSimpleObject()
{
	CIFXSubject::PreDestruct();
}

IFXRESULT IFXAPI_CALLTYPE CIFXSimpleObject_Factory(IFXREFIID iid, void** ppv)
{
	IFXRESULT result = IFX_OK;

	if( ppv )
	{

		CIFXSimpleObject *pComponent = new CIFXSimpleObject;

		if ( pComponent )
		{

			pComponent->AddRef();

			result = pComponent->QueryInterface( iid, ppv );

			pComponent->Release();
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

U32 CIFXSimpleObject::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXSimpleObject::Release()
{
	if (--m_uRefCount)
		return m_uRefCount;

	delete this;
	return 0;
}

IFXRESULT CIFXSimpleObject::QueryInterface(IFXREFIID riid, void **ppv)
{
	IFXRESULT result = IFX_OK;

	if ( ppv )
	{
		if ( riid == IID_IFXUnknown )
		{
			*ppv = (IFXUnknown*)this;
			AddRef();
		}
		else if ( riid == IID_IFXSubject )
		{
			*ppv = (IFXSubject*)this;
			AddRef();
		}
		else
		{
			*ppv = NULL;
			result = IFX_E_UNSUPPORTED;
		}
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXSimpleObject::Attach( IFXObserver* pInObserver,
									U32 uInIntrestBits,
									IFXREFIID rIType,
									U32 shiftBits )
{
	return CIFXSubject::Attach(pInObserver, uInIntrestBits, rIType, shiftBits);
}

IFXRESULT CIFXSimpleObject::Detach(IFXObserver* pObs)
{
	return CIFXSubject::Detach(pObs);
}

void CIFXSimpleObject::PostChanges(U32 changedBits)
{
	CIFXSubject::PostChanges(changedBits);
}

void CIFXSimpleObject::PreDestruct()
{
	CIFXSubject::PreDestruct();
}
