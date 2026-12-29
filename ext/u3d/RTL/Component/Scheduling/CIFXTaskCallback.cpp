//***************************************************************************
//
//  Copyright (c) 2004 - 2006 Intel Corporation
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

#include "CIFXTaskCallback.h"

U32 CIFXTaskCallback::AddRef()
{
	return ++m_refCount;
}

U32 CIFXTaskCallback::Release()
{
	if ( !( --m_refCount ) )
	{
		delete this;

		return 0;
	}

	return m_refCount;
}

IFXRESULT CIFXTaskCallback::QueryInterface(
								IFXREFIID	interfaceId,
								void**		ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXTask )
		{
			*ppInterface = ( IFXTask* ) this;
		}
		else if ( interfaceId == IID_IFXTaskCallback )
		{
			*ppInterface = ( IFXTaskCallback* ) this;
		}
		else if ( interfaceId == IID_IFXUnknown )
		{
			*ppInterface = ( IFXUnknown* ) this;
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

IFXRESULT CIFXTaskCallback::Execute(
								IFXTaskData*	pTaskData )
{
	IFXRESULT	result	= IFX_OK;

	if ( m_pCallbackFunction )
		result = m_pCallbackFunction( pTaskData );

	return result;
}

IFXTaskCallbackFunction* CIFXTaskCallback::GetFunction() const
{
	return m_pCallbackFunction;
}

void CIFXTaskCallback::SetFunction(
							IFXTaskCallbackFunction*	pCallbackFunction )
{
	m_pCallbackFunction = pCallbackFunction;
}

CIFXTaskCallback::CIFXTaskCallback() :
	m_refCount( 0 ),
	m_pCallbackFunction( NULL )
{
}

CIFXTaskCallback::~CIFXTaskCallback()
{
}

IFXRESULT IFXAPI_CALLTYPE CIFXTaskCallback_Factory(
			IFXREFIID	interfaceId,
			void**		ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{

		CIFXTaskCallback	*pComponent	= new CIFXTaskCallback;

		if ( pComponent )
		{

			pComponent->AddRef();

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
