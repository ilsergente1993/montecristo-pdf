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
//	IFXTimeManager.h
//
//	DESCRIPTION
//		This module defines the IFXTimeManager class.  It is used to...
//
//	NOTES
//
//***************************************************************************

#ifndef __IFXTimeManager_H__
#define __IFXTimeManager_H__

#include "IFXUnknown.h"
#include "IFXTask.h"
#include "IFXClock.h"

IFXDEFINE_GUID(IID_IFXTimeManager,
0xad4a0942, 0xb21a, 0x11d5, 0x9a, 0xe4, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

class IFXTimeManager : public IFXTask {
public:

	virtual IFXRESULT IFXAPI  Initialize(IFXCoreServices * pCoreServices) = 0;

	virtual IFXRESULT IFXAPI  Cleanup() = 0;

	virtual IFXRESULT IFXAPI  GetTaskManager(IFXTaskManager ** ppTaskManager) = 0;

	virtual IFXRESULT IFXAPI  SetTimer(IFXNotificationId id, U32 start, U32 period, U32 duration, U32 * pTimerId) = 0;

	virtual IFXRESULT IFXAPI  KillTimer(U32 timerId) = 0;

	virtual IFXRESULT IFXAPI  RegisterTask(IFXTask *pTask, U32 start, U32 period, U32 duration, IFXTaskHandle * pTaskHandle) = 0;

	virtual IFXRESULT IFXAPI  UnregisterTask(IFXTaskHandle taskHandle) = 0;
};

#endif
