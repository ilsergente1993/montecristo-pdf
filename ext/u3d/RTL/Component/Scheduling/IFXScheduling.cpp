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

#include "IFXPlugin.h"
#include "IFXSchedulingCIDs.h"
#include "IFXMemory.h"
#include "IFXOSUtilities.h"

extern IFXRESULT IFXAPI_CALLTYPE CIFXClock_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXCollisionManager_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXErrorInfo_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXSimulationInfo_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXNotificationInfo_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXNotificationManager_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXScheduler_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXSchedulerInfo_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXSimulationManager_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXSystemManager_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXTaskData_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXTaskManager_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXTaskManagerNode_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXTaskManagerView_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXTimeManager_Factory( IFXREFIID interfaceId, void** ppInterface );

extern IFXRESULT IFXAPI_CALLTYPE CIFXTaskCallback_Factory( IFXREFIID interfaceId, void** ppInterface );

extern U32 g_countActiveObjects;

static IFXComponentDescriptor gs_componentDescriptorList[] =
{
	{
		&CID_IFXClock,
		{CIFXClock_Factory}, 1
	},
	{
		&CID_IFXErrorInfo,
		{CIFXErrorInfo_Factory}, 1
	},
	{
		&CID_IFXNotificationInfo,
		{CIFXNotificationInfo_Factory}, 1
	},
	{
		&CID_IFXNotificationManager,
		{CIFXNotificationManager_Factory}, 1
	},
	{
		&CID_IFXScheduler,
		{CIFXScheduler_Factory}, 1
	},
	{
		&CID_IFXSchedulerInfo,
		{CIFXSchedulerInfo_Factory}, 1
	},
	{
		&CID_IFXSimulationManager,
		{CIFXSimulationManager_Factory}, 1
	},
	{
		&CID_IFXSimulationInfo,
		{CIFXSimulationInfo_Factory}, 1
	},
	{
		&CID_IFXSystemManager,
		{CIFXSystemManager_Factory}, 1
	},
	{
		&CID_IFXTaskData,
		{CIFXTaskData_Factory}, 1
	},
	{
		&CID_IFXTaskManager,
		{CIFXTaskManager_Factory}, 1
	},
	{
		&CID_IFXTaskManagerNode,
		{CIFXTaskManagerNode_Factory}, 1
	},
	{
		&CID_IFXTaskManagerView,
		{CIFXTaskManagerView_Factory}, 1
	},
	{
		&CID_IFXTimeManager,
		{CIFXTimeManager_Factory}, 1
	},
	{
		&CID_IFXTaskCallback,
		{CIFXTaskCallback_Factory}, 1
	}
};

IFXRESULT IFXAPI_CALLTYPE IFXSchedulingStartup()
{
	IFXRESULT result = IFX_OK;

	IFXOSInitialize();

	IFXDEBUG_STARTUP();

	return result;
}

IFXRESULT IFXAPI_CALLTYPE IFXSchedulingShutdown()
{
	IFXRESULT result = IFX_OK;

	IFXDEBUG_SHUTDOWN();

	IFXOSUninitialize();

	return result;
}

extern "C"
IFXRESULT IFXAPI IFXPluginRegister(
								   U32* pComponentNumber,
								   IFXComponentDescriptor** ppComponentDescriptorList )
{
	IFXRESULT result = IFX_OK;

#ifdef U3D_STATIC_PLUGINS

	static BOOL s_started = FALSE;
	if( !s_started )
	{
		IFXSchedulingStartup();
		s_started = TRUE;
	}
#endif

	if( 0 != pComponentNumber && 0 != ppComponentDescriptorList )
	{
		*pComponentNumber =
			sizeof(gs_componentDescriptorList)/sizeof(IFXComponentDescriptor);
		*ppComponentDescriptorList = gs_componentDescriptorList;
	}
	else
		result = IFX_E_PARAMETER_NOT_INITIALIZED;

	return result;
}

extern "C"
IFXRESULT IFXAPI IFXPluginCanUnloadNow()
{
	IFXRESULT result = IFX_OK;

	if( 0 != g_countActiveObjects )

		result = IFX_E_NOT_DONE;

	return result;
}
