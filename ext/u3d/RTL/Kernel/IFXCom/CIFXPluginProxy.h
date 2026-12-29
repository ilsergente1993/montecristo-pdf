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

#ifndef __CIFXPluginProxy_H__
#define __CIFXPluginProxy_H__

#include "IFXPlugin.h"
#include "IFXString.h"
#include "IFXOSLoader.h"

class CIFXPluginProxy;

struct IFXPluginComponentDescriptor : public IFXComponentDescriptor
{
	CIFXPluginProxy*	pPluginProxy;
};

class CIFXPluginProxy
{
public:
	CIFXPluginProxy();
	~CIFXPluginProxy();

	U32 IFXAPI  AddRef ();
	U32 IFXAPI  Release ();

	IFXRESULT Initialize( const IFXString* name   );

	IFXRESULT RetrieveComponentDescriptors();

	IFXRESULT CreateComponent( const IFXComponentDescriptor* pComponentDescriptor,
							   const IFXCID& rComponentId,
							   const IFXIID& rInterfaceId,
							   void** ppInterface );

	IFXPluginComponentDescriptor* GetComponentDescriptorList();

	IFXDID *GetDidsList();

	U32 GetComponentNumber();

	U32 GetDidsNumber();

    IFXRESULT Unload();

protected:

    IFXRESULT Load();

    BOOL	  IsLoaded();

	IFXRESULT CopyComponentDescriptorList(
					const U32 numberOfComponents,
					const IFXComponentDescriptor* pComponentDescriptorList );

	IFXRESULT CopyDidsList(
					const U32 numberOfDids,
					const IFXDID* pDidsList );

	IFXRESULT UpdateFactoryPointers();

private:
	U32 m_refCount;

    IFXHANDLE m_handle;

    IFXString m_name;

	IFXPluginComponentDescriptor* m_pComponentDescriptorList;
	U32	m_componentNumber;
	U32	m_didsNumber;

	IFXCID* m_pCIDList;
	IFXDID* m_pDIDList;
};

IFXINLINE IFXPluginComponentDescriptor* CIFXPluginProxy::GetComponentDescriptorList()
{
	return m_pComponentDescriptorList;
}

IFXINLINE IFXDID *CIFXPluginProxy::GetDidsList()
{
	return m_pDIDList;
}

IFXINLINE U32 CIFXPluginProxy::GetComponentNumber()
{
	return m_componentNumber;
}

IFXINLINE U32 CIFXPluginProxy::GetDidsNumber()
{
	return m_didsNumber;
}

#endif
