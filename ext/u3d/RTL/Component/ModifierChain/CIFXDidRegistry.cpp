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

#include "CIFXDidRegistry.h"

static CIFXDidRegistry* gs_pSingleton = NULL;

CIFXDidRegistry::CIFXDidRegistry()
{
	m_uRefCount      = 0;
	gs_pSingleton    = this;
}

CIFXDidRegistry::~CIFXDidRegistry()
{
	gs_pSingleton = NULL;
}

U32 CIFXDidRegistry::AddRef(void)
{

	return ++m_uRefCount;
}

U32 CIFXDidRegistry::Release(void)
{

	if ( !( --m_uRefCount ) )
	{
		delete this;
		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXDidRegistry::QueryInterface( IFXREFIID interfaceId,
                                           void**    ppInterface )
{
	IFXRESULT result = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXUnknown* ) this;
		else if ( interfaceId == IID_IFXSubject )
			*ppInterface = ( IFXSubject* ) this;
		else if ( interfaceId == IID_IFXDidRegistry )
			*ppInterface = ( IFXDidRegistry* ) this;
		else
		{
			*ppInterface = NULL;
			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT IFXAPI_CALLTYPE CIFXDidRegistry_Factory(IFXREFIID interfaceId, void **ppInterface)
{
	IFXRESULT	result;

	if ( ppInterface )
	{

		if ( gs_pSingleton )
		{

			result = gs_pSingleton->QueryInterface( interfaceId, ppInterface );
		}
		else
		{

			CIFXDidRegistry *pComponent	= new CIFXDidRegistry;

			if ( pComponent )
			{

				pComponent->AddRef();

				result = pComponent->QueryInterface( interfaceId, ppInterface );

				pComponent->Release();
			}
			else
				result = IFX_E_OUT_OF_MEMORY;
		}
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

U32 CIFXDidRegistry::GetDidFlags( IFXREFDID rInDataElement )
{
	U32 *Flags = 0;
	if(m_Didhash.Find(rInDataElement, Flags))
	{
		return *Flags;
	}

	return 0;

}

IFXRESULT CIFXDidRegistry::CopyDID( IFXREFDID rInDataElement, IFXREFDID rInTemplate)
{
	IFXRESULT result = IFX_OK;
	IFXASSERT(!(rInDataElement == rInTemplate));
	if(IFXSUCCESS(result))
	{
		U32 *Flags = 0;
		if(m_Didhash.Find(rInTemplate, Flags))
		{
			m_Didhash[rInDataElement] = *Flags;
		}
	}

	return result;

}

IFXRESULT CIFXDidRegistry::AddDID( IFXREFDID rInDataElement, U32 in_Flags)
{
	m_Didhash[rInDataElement] = in_Flags;

	return IFX_OK;
}
