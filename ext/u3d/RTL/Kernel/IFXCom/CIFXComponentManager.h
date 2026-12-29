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

#ifndef __CIFXComponentManager_H__
#define __CIFXComponentManager_H__

#include "IFXDataTypes.h"
#include "IFXResult.h"
#include "IFXGUID.h"
#include "IFXArray.h"

class CIFXGuidHashMap;
class CIFXPluginProxy;
struct IFXComponentDescriptor;

class CIFXComponentManager
{
public:
	CIFXComponentManager();
	virtual ~CIFXComponentManager();

	U32 IFXAPI  AddRef ();
	U32 IFXAPI  Release ();

	IFXRESULT Initialize();

	IFXRESULT RegisterComponent (
				const IFXComponentDescriptor* pComponentDescriptor);

	IFXRESULT CreateComponent(  const IFXCID& rComponentId,
								const IFXIID& rInterfaceId,
								void** ppInterface);

	IFXRESULT UnloadAllPlugins();

	IFXArray<IFXDID*> *GetPluginsDids();

protected:

	IFXRESULT FindPlugins();

	IFXRESULT RegisterPlugins();

private:
	U32 m_refCount;

	CIFXPluginProxy* m_pPluginProxyList;

	U32				 m_pluginNumber;

	CIFXGuidHashMap* m_pGuidHashMap;

	IFXArray<IFXDID*> *m_pDidsList;
};

#endif
