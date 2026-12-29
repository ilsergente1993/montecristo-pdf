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

#include "CIFXConnector.h"
#include "IFXDebug.h"

U32 CIFXConnector::AddRef()
{
	return ++m_refCount;
}

U32 CIFXConnector::Release()
{
	if ( !( --m_refCount ) )
	{
		delete this;

		return 0;
	}

	return m_refCount;
}

IFXRESULT CIFXConnector::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXConnection )
		{
			*ppInterface = ( IFXConnection* ) this;
		}
		else if ( interfaceId == IID_IFXConnectionServer ||
				  interfaceId == IID_IFXUnknown )
		{
			*ppInterface = ( IFXConnectionServer* ) this;
		}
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

IFXRESULT CIFXConnector::GetReference(
							IFXREFIID	rInterfaceId,
							void**		ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( m_pServerUnknown )
	{
		result = m_pServerUnknown->QueryInterface(
										rInterfaceId,
										ppInterface );
	}
	else
		result = IFX_E_CONNECTION_SEVERED;

	return result;
}

IFXRESULT CIFXConnector::SetReference( IFXUnknown* pUnknown )
{

	m_pServerUnknown = pUnknown;

	return IFX_OK;
}

CIFXConnector::CIFXConnector() :
	m_refCount( 0 ),
	m_pServerUnknown( NULL )
{
}

CIFXConnector::~CIFXConnector()
{

	IFXASSERT( !m_pServerUnknown );
}

IFXRESULT IFXAPI_CALLTYPE CIFXConnector_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{

		CIFXConnector	*pComponent	= new CIFXConnector;

		if ( pComponent )
		{

			pComponent->AddRef();

			if ( IFXSUCCESS( result ) )
				result = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}
