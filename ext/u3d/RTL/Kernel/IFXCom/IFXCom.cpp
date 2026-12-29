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
#include "IFXDebug.h"
#include "IFXOSUtilities.h"
#include "CIFXInterleavedData.h"
#include "CIFXTextureObject.h"
#include "CIFXModel.h"

static CIFXComponentManager* gs_pComponentManager = 0;
extern U32 g_countActiveObjects;
#ifdef U3D_STATIC_PLUGINS
IFXRESULT IFXAPI_CALLTYPE IFXCoreStartup();
#endif

extern "C"
IFXRESULT IFXAPI IFXCOMInitialize()
{
	IFXRESULT result = IFX_OK;

#ifdef U3D_STATIC_PLUGINS

	static BOOL s_coreStarted = FALSE;
	if( !s_coreStarted )
	{
		IFXCoreStartup();
		s_coreStarted = TRUE;
	}
#endif

	if( 0 == gs_pComponentManager )
	{
		gs_pComponentManager = new CIFXComponentManager;
		if( 0 != gs_pComponentManager )
		{
			gs_pComponentManager->AddRef();
			result = gs_pComponentManager->Initialize();
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}
	else
	{

		gs_pComponentManager->AddRef();
	}

	return result;
}

extern "C"
IFXRESULT IFXAPI IFXCOMUninitialize()
{
	IFXRESULT result = IFX_OK;

	if( 0 != gs_pComponentManager )
	{
		result = gs_pComponentManager->UnloadAllPlugins();

		if( 0 == gs_pComponentManager->Release() )
		{
			gs_pComponentManager = 0;
		}
	}
	else
		result = IFX_E_NOT_INITIALIZED;

	return result;
}

extern "C"
IFXRESULT IFXAPI IFXCreateComponent( IFXREFCID  rComponentId,
									IFXREFIID  rInterfaceId,
									void**   ppInterface )
{
	IFXRESULT result = IFX_OK;

	if( 0 != gs_pComponentManager && 0 != ppInterface )
	{
		result = gs_pComponentManager->CreateComponent( rComponentId,
			rInterfaceId,
			ppInterface);
	}
	else
		result = IFX_E_NOT_INITIALIZED;

	return result;
}

extern "C"
IFXRESULT IFXAPI IFXRegisterComponent(
									  IFXComponentDescriptor* pComponentDescriptor )
{
	IFXRESULT result = IFX_OK;

	if( 0 != gs_pComponentManager )
	{
		if( 0 != pComponentDescriptor )
			result = gs_pComponentManager->RegisterComponent( pComponentDescriptor );
		else
			result = IFX_E_INVALID_POINTER;
	}
	else
		result = IFX_E_NOT_INITIALIZED;

	return result;
}

extern "C"
IFXRESULT IFXAPI IFXGetPluginsDids( IFXArray<IFXDID*> *&pDidsList )
{
	IFXRESULT result = IFX_OK;

	if( 0 != gs_pComponentManager )
	{
		pDidsList = gs_pComponentManager->GetPluginsDids();
	}
	else
		result = IFX_E_NOT_INITIALIZED;

	return result;
}

IFXRESULT IFXAPI_CALLTYPE IFXCoreStartup()
{
	IFXRESULT result = IFX_OK;

	IFXOSInitialize();

	IFXDEBUG_STARTUP();

	return result;
}

IFXRESULT IFXAPI_CALLTYPE IFXCoreShutdown()
{
	IFXRESULT result = IFX_OK;

	if( 0 != g_countActiveObjects )
		result = IFX_E_NOT_DONE;

	CIFXInterleavedData::Shutdown();
	CIFXTextureObject::Shutdown();
	CIFXModel::Shutdown();

	IFXDEBUG_SHUTDOWN();

	IFXOSUninitialize();

	return result;
}
