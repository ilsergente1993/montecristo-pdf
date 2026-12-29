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

#include "CIFXComponentManager.h"
#include "CIFXGuidHashMap.h"
#include "CIFXPluginProxy.h"
#include "IFXOSFileIterator.h"
#include "IFXCOM.h"

extern IFXComponentDescriptor g_coreComponentDescriptorList[];
extern U32 g_coreComponentNumber;

CIFXComponentManager::CIFXComponentManager()
{
	m_refCount = 0;
	m_pGuidHashMap = NULL;
	m_pPluginProxyList = NULL;
	m_pluginNumber = 0;
	m_pDidsList = NULL;
}

CIFXComponentManager::~CIFXComponentManager()
{
	if( NULL != m_pGuidHashMap )
		delete m_pGuidHashMap;
	m_pGuidHashMap = NULL;

	if( NULL != m_pPluginProxyList )
	{
		delete [] m_pPluginProxyList;
		m_pPluginProxyList = NULL;
	}

	m_pluginNumber = 0;

	if( NULL != m_pDidsList )
	{
		m_pDidsList->Clear();
		delete m_pDidsList;
	}
}

U32 CIFXComponentManager::AddRef()
{
	return ++m_refCount;
}

U32 CIFXComponentManager::Release()
{
	if(!(--m_refCount))
	{
		delete this;
		return 0;
	}
	return m_refCount;
}

IFXRESULT CIFXComponentManager::Initialize()
{
	IFXRESULT result = IFX_OK;

	if( IFXSUCCESS( result ) )
	{
		if( NULL != m_pDidsList )
		{
			m_pDidsList->Clear();
			delete m_pDidsList;
		}

		m_pDidsList = new IFXArray<IFXDID*>;

		if( NULL == m_pDidsList )
			result = IFX_E_OUT_OF_MEMORY;
	}

	if ( NULL != m_pGuidHashMap)
	{
		delete m_pGuidHashMap;
	}

	m_pGuidHashMap = new CIFXGuidHashMap;

	if ( NULL != m_pGuidHashMap)
	{

		result = m_pGuidHashMap->Initialize( g_coreComponentNumber,
											 g_coreComponentDescriptorList);

		if(IFXSUCCESS(result))
			result = FindPlugins();

		if(IFXSUCCESS(result))
			result = RegisterPlugins();
	}
	else
		result = IFX_E_OUT_OF_MEMORY;

	return result;
}

IFXRESULT CIFXComponentManager::RegisterComponent (
			const IFXComponentDescriptor* pComponentDescriptor)
{
	IFXRESULT result = IFX_OK;

	IFXASSERT(m_pGuidHashMap);

	if ( NULL != m_pGuidHashMap )
		result = m_pGuidHashMap->Add( pComponentDescriptor );
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXASSERTBOX( (result == IFX_OK),
		"CIFXComponentManager::RegisterComponent - component was not registered");

	return result;
}

IFXRESULT CIFXComponentManager::CreateComponent( const IFXCID& rComponentId,
												 const IFXIID& rInterfaceId,
												 void** ppInterface)
{
	IFXRESULT result = IFX_OK;

	if( NULL != m_pGuidHashMap )
	{
		const IFXComponentDescriptor* pComponentDescriptor;

		result = m_pGuidHashMap->Find( rComponentId, &pComponentDescriptor );

		if( IFXSUCCESS(result) )
		{
			if( NULL != pComponentDescriptor->pFactoryFunction )
			{

				if (pComponentDescriptor->Version >= 0)
					result = (pComponentDescriptor->pFactoryFunction)
								(rInterfaceId, ppInterface);
				else
					result = (pComponentDescriptor->pCLIFactoryFunction)
								(rComponentId, rInterfaceId, ppInterface);
			}
			else
			{
				const IFXPluginComponentDescriptor* pPluginComponentDescriptor =
					static_cast<const IFXPluginComponentDescriptor*>(pComponentDescriptor);

				CIFXPluginProxy* pPluginProxy =
					pPluginComponentDescriptor->pPluginProxy;

				if( NULL != pPluginProxy )
				{
					result = pPluginProxy->CreateComponent(
									pComponentDescriptor, rComponentId,
									rInterfaceId, ppInterface );
				}
			}
		}
		else
			result = IFX_E_COMPONENT;
	}
	else
		result = IFX_E_NOT_INITIALIZED;

	return result;
}

IFXRESULT CIFXComponentManager::UnloadAllPlugins()
{
	IFXRESULT result = IFX_OK;

	U32 i;
	for( i = 0; i < m_pluginNumber; ++i )
	{
		if( IFXFAILURE( m_pPluginProxyList[i].Unload()) )
			result = IFX_W_CANNOT_UNLOAD;
    }

	return result;
}

IFXRESULT CIFXComponentManager::FindPlugins()
{
	IFXRESULT result = IFX_OK;

    IFXString path = "";
#if defined( U3D_STATIC_PLUGINS )

	IFXString plugins = L"IFXImporting:IFXScheduling:";
	m_pluginNumber = 2;
#elif defined( RENDERING )
#ifdef WIN32
    IFXString plugins = "IFXExporting.dll:IFXImporting.dll:IFXScheduling.dll:IFXRendering.dll:";
#else
	IFXString plugins = "libIFXExporting.so:libIFXImporting.so:libIFXScheduling.so:libIFXRendering.so:";
#endif
	m_pluginNumber = 4;
#else
#ifdef WIN32
    IFXString plugins = "IFXExporting.dll:IFXImporting.dll:IFXScheduling.dll:";
#else
    IFXString plugins = "libIFXExporting.so:libIFXImporting.so:libIFXScheduling.so:";
#endif
	m_pluginNumber = 3;
#endif

    if( 0 != m_pluginNumber )
    {
		IFXString current;

        IFXDELETE_ARRAY( m_pPluginProxyList );
        m_pPluginProxyList = new CIFXPluginProxy[m_pluginNumber];

        if( NULL != m_pPluginProxyList )
        {
			U32 index1 = 0, index2 = 0;
			U32 length = plugins.Length();

			IFXCHAR* workString = (IFXCHAR*)IFXAllocate( (length+1)*sizeof(IFXCHAR) );

			if( NULL != workString )
				memcpy( workString, plugins.Raw(), (length + 1) * sizeof(IFXCHAR) );
			else
				result = IFX_E_OUT_OF_MEMORY;

			U32 i;
            for( i = 0; i < m_pluginNumber && IFXSUCCESS(result); i++ )
            {

                index2++;
                while( workString[index2] != IFXOSFI_DELIM[0] )
                {
                    if( 0 == workString[index2] )
                    {

                        result = IFX_E_INVALID_RANGE;
                        break;
                    }
                    index2++;
                }

                workString[index2] = 0;

                current.Assign( &path );

                current.Concatenate( &workString[index1] );

                m_pPluginProxyList[i].AddRef();
                m_pPluginProxyList[i].Initialize( &current  );

                index1 = index2 + 1;
            }

			if( NULL != workString )
				IFXDeallocate( workString );
        }
        else
        {
            result = IFX_E_OUT_OF_MEMORY;
        }
    }

	return result;
}

IFXRESULT CIFXComponentManager::RegisterPlugins()
{
	IFXRESULT result = IFX_OK;

	if( NULL != m_pPluginProxyList && 0 != m_pluginNumber )
	{

		U32 i;
		for( i = 0; i < m_pluginNumber; ++i )
		{
			result = m_pPluginProxyList[i].RetrieveComponentDescriptors();

			if( IFXSUCCESS(result) )
			{
				const IFXPluginComponentDescriptor* pluginComponentDescriptorList =
					m_pPluginProxyList[i].GetComponentDescriptorList();

				U32 j, limit = m_pPluginProxyList[i].GetComponentNumber();
				for( j = 0; j < limit && IFXSUCCESS( result ); ++j )
				{
					result = RegisterComponent( &pluginComponentDescriptorList[j] );
				}
			}

			if( IFXSUCCESS( result ) )
			{
				IFXDID *pDIDsList = m_pPluginProxyList[i].GetDidsList();

				U32 j, limit = m_pPluginProxyList[i].GetDidsNumber();

				if( m_pDidsList )
				{
					for( j = 0; j < limit; j++ )
					{
						m_pDidsList->CreateNewElement();
						m_pDidsList->GetElement(j) = &pDIDsList[j];
					}
				}
				else
					result = IFX_E_NOT_INITIALIZED;
			}
		}
	}

	return result;
}

IFXArray<IFXDID*> *CIFXComponentManager::GetPluginsDids()
{
	return m_pDidsList;
}
