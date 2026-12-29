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
//	CIFXPluginProxy.cpp
//
//	DESCRIPTION:
//		Implementation of the CIFXPluginProxy class.
//
//	NOTES
//*****************************************************************************

#include "CIFXPluginProxy.h"
#include "IFXCOM.h"

#ifdef U3D_STATIC_PLUGINS

#include <wchar.h>

extern "C" {
IFXRESULT IFXAPI IFXImporting_PluginRegister( U32*, IFXComponentDescriptor** );
IFXRESULT IFXAPI IFXImporting_PluginCanUnloadNow();
IFXRESULT IFXAPI IFXScheduling_PluginRegister( U32*, IFXComponentDescriptor** );
IFXRESULT IFXAPI IFXScheduling_PluginCanUnloadNow();
}

namespace {

struct StaticPlugin
{
	const IFXCHAR* name;
	IFXPluginRegisterFunction registerFunction;
	IFXPluginCanUnloadNowFunction canUnloadNowFunction;
};

const StaticPlugin s_staticPlugins[] =
{
	{ L"IFXImporting", IFXImporting_PluginRegister, IFXImporting_PluginCanUnloadNow },
	{ L"IFXScheduling", IFXScheduling_PluginRegister, IFXScheduling_PluginCanUnloadNow },
};

IFXHANDLE StaticPluginLoad( const IFXCHAR* pName )
{
	for( size_t i = 0; i < sizeof(s_staticPlugins)/sizeof(s_staticPlugins[0]); ++i )
		if( NULL != pName && 0 == wcscmp( pName, s_staticPlugins[i].name ) )
			return (IFXHANDLE)&s_staticPlugins[i];
	return 0;
}

IFXOSFUNC StaticPluginGetAddress( const IFXHANDLE handle, const char* pFuncName )
{
	const StaticPlugin* pPlugin = (const StaticPlugin*)handle;
	if( NULL == pPlugin || NULL == pFuncName )
		return NULL;
	if( 0 == strcmp( pFuncName, "IFXPluginRegister" ) )
		return (IFXOSFUNC)pPlugin->registerFunction;
	if( 0 == strcmp( pFuncName, "IFXPluginCanUnloadNow" ) )
		return (IFXOSFUNC)pPlugin->canUnloadNowFunction;
	return NULL;
}

IFXRESULT StaticPluginRelease( const IFXHANDLE )
{
	return IFX_OK;
}

}

#define IFXLoadLibrary StaticPluginLoad
#define IFXGetAddress StaticPluginGetAddress
#define IFXReleaseLibrary StaticPluginRelease
#endif

CIFXPluginProxy::CIFXPluginProxy() :
	m_refCount( 0 ),
	m_handle( 0 ),
	m_pComponentDescriptorList( NULL ),
	m_componentNumber( 0 ),
	m_didsNumber( 0 ),
	m_pCIDList( NULL ),
	m_pDIDList( NULL )
{
}

CIFXPluginProxy::~CIFXPluginProxy()
{
	m_refCount = 0;
	m_name.Clear();

	IFXDELETE_ARRAY( m_pComponentDescriptorList );
	IFXDELETE_ARRAY( m_pCIDList );
	IFXDELETE_ARRAY( m_pDIDList );
}

U32 CIFXPluginProxy::AddRef()
{
	return ++m_refCount;
}

U32 CIFXPluginProxy::Release()
{
	if(!(--m_refCount))
	{
		delete this;
		return 0;
	}
	return m_refCount;
}

IFXRESULT CIFXPluginProxy::Initialize( const IFXString* name   )
{
	IFXRESULT result = IFX_OK;

	if( NULL != name )
		m_name.Assign(name);
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXPluginProxy::RetrieveComponentDescriptors()
{
	IFXRESULT result = IFX_OK;

	if( IFX_FALSE == IsLoaded() )
		result = Load();

	if( IFXSUCCESS(result) )
	{
		IFXPluginRegisterFunction pRegister =
					(IFXPluginRegisterFunction)IFXGetAddress(
					m_handle,
					"IFXPluginRegister" );
		if( NULL != pRegister )
		{
			U32 componentNumber = 0;
			IFXComponentDescriptor* pComponentDescriptorList = NULL;

			result = pRegister( &componentNumber, &pComponentDescriptorList );

			if( IFXSUCCESS(result) )
			{

				result = CopyComponentDescriptorList(
										componentNumber,
										pComponentDescriptorList );
			}
		}
		else
			result = IFX_E_INVALID_POINTER;

		if( IFXSUCCESS( result ) )
		{
			IFXPluginRegisterDidsFunction pRegisterDids =
				(IFXPluginRegisterDidsFunction)IFXGetAddress(
				m_handle,
				"IFXPluginRegisterDids" );

			if( NULL != pRegisterDids )
			{
				U32 didsNumber = 0;
				IFXDID *pDidsList = NULL;

				result = pRegisterDids( &didsNumber, &pDidsList );

				if( IFXSUCCESS( result ) )
				{
					result = CopyDidsList( didsNumber, pDidsList );
				}
			}
		}

		Unload();
	}

	return result;
}

IFXRESULT CIFXPluginProxy::CreateComponent(
	const IFXComponentDescriptor* pComponentDescriptor,
	const IFXCID& rComponentId,
	const IFXIID& rInterfaceId,
	void** ppInterface)
{
	IFXRESULT result = IFX_OK;

	if( IFX_FALSE == IsLoaded() )
	{
		result = Load();
		if( IFXSUCCESS(result) )
			result = UpdateFactoryPointers();
	}

	if( IFXSUCCESS(result) )
	{
		if (pComponentDescriptor->Version >= 0)
			result = (pComponentDescriptor->pFactoryFunction)
			(rInterfaceId, ppInterface);
		else
			result = (pComponentDescriptor->pCLIFactoryFunction)
			(rComponentId, rInterfaceId, ppInterface);
	}

	return result;
}

IFXRESULT CIFXPluginProxy::Unload()
{
	IFXRESULT result = IFX_OK;

	if( IFX_TRUE == IsLoaded() )
	{
		IFXPluginCanUnloadNowFunction pCanUnloadNow =
				(IFXPluginCanUnloadNowFunction)IFXGetAddress(
				m_handle,
				"IFXPluginCanUnloadNow" );
		if( NULL != pCanUnloadNow )
		{
			result = pCanUnloadNow();

			if( IFXSUCCESS(result) && m_handle )
				result = IFXReleaseLibrary(m_handle);
		}
		else
			result = IFX_E_INVALID_POINTER;
	}

	if( IFXSUCCESS(result) )
	{
		m_handle = 0;
		U32 i;

		for( i = 0; i < m_componentNumber; ++i )
			m_pComponentDescriptorList[i].pFactoryFunction = NULL;
	}

	return result;
}

IFXRESULT CIFXPluginProxy::Load()
{
	IFXRESULT result = IFX_OK;

	m_handle = IFXLoadLibrary( m_name.Raw() );
	if( 0 == m_handle )
	{
		result = IFX_E_INVALID_FILE;
	}

	return result;
}

IFXRESULT CIFXPluginProxy::IsLoaded()
{
	IFXRESULT result = IFX_TRUE;

	if( 0 == m_handle )
		result = IFX_FALSE;

	return result;
}

IFXRESULT CIFXPluginProxy::CopyComponentDescriptorList(
	const U32 componentNumber,
	const IFXComponentDescriptor* pComponentDescriptorList )
{
	IFXRESULT result = IFX_OK;

	if( 0 == componentNumber || NULL == pComponentDescriptorList)
		result = IFX_E_NOT_INITIALIZED;

	if( IFXSUCCESS(result) )
	{
		m_componentNumber = componentNumber;

		if( NULL != m_pCIDList )
			delete [] m_pCIDList;

		m_pCIDList = new IFXCID[componentNumber];

		if( NULL != m_pComponentDescriptorList )
			delete [] m_pComponentDescriptorList;

		m_pComponentDescriptorList =
			new IFXPluginComponentDescriptor[componentNumber];

		if( NULL != m_pComponentDescriptorList && NULL != m_pCIDList )
		{
			U32 i;
			for( i = 0; i < componentNumber; ++i )
			{
				m_pCIDList[i] = *(pComponentDescriptorList[i].pComponentId);

				m_pComponentDescriptorList[i].pFactoryFunction =
					pComponentDescriptorList[i].pFactoryFunction;

				m_pComponentDescriptorList[i].Version =
					pComponentDescriptorList[i].Version;
				m_pComponentDescriptorList[i].pPluginProxy = this;

				m_pComponentDescriptorList[i].pComponentId = &m_pCIDList[i];
			}
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}

	return result;
}

IFXRESULT CIFXPluginProxy::CopyDidsList(
	const U32 didsNumber,
	const IFXDID* pDidsList )
{
	IFXRESULT result = IFX_OK;

	if( 0 == didsNumber || NULL == pDidsList)
		result = IFX_E_NOT_INITIALIZED;

	if( IFXSUCCESS(result) )
	{
		m_didsNumber = didsNumber;

		if( NULL != m_pDIDList )
			delete [] m_pDIDList;

		m_pDIDList = new IFXDID[didsNumber];

		if( NULL != m_pDIDList )
		{
			U32 i;
			for( i = 0; i < didsNumber; ++i )
			{
				m_pDIDList[i] = pDidsList[i];
			}
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}

	return result;
}

IFXRESULT CIFXPluginProxy::UpdateFactoryPointers()
{
	IFXRESULT result = IFX_OK;

	IFXPluginRegisterFunction pRegister =
		(IFXPluginRegisterFunction)IFXGetAddress(
		m_handle,
		"IFXPluginRegister" );
	if( NULL != pRegister && NULL != m_pComponentDescriptorList )
	{
		IFXComponentDescriptor* pComponentDescriptorList = NULL;
		U32 didsNumber = 0;

		result = pRegister( &didsNumber,
			&pComponentDescriptorList );

		if( IFXSUCCESS(result) )
		{
			U32 i;
			for( i = 0; i < didsNumber; ++i )
			{
				m_pComponentDescriptorList[i].pFactoryFunction =
					pComponentDescriptorList[i].pFactoryFunction;
			}
		}
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}
