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

#ifndef IFXNotificationManager_h
#define IFXNotificationManager_h

#include "IFXCoreServices.h"
#include "IFXErrorInfo.h"
#include "IFXNotificationInfo.h"
#include "IFXSchedulerTypes.h"
#include "IFXTask.h"
#include "IFXTaskManager.h"
#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXNotificationManager,
0xad4a0940, 0xb21a, 0x11d5, 0x9a, 0xe4, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

class IFXNotificationManager : public IFXTask {
public:

	virtual IFXRESULT IFXAPI  GetNextType(IFXNotificationType * pType) = 0;

	virtual IFXRESULT IFXAPI  GetNextId(IFXNotificationId * pId) = 0;

	virtual IFXRESULT IFXAPI  AddEventId(U32 key, IFXNotificationId id) = 0;

	virtual IFXRESULT IFXAPI  FindEventId(U32 key, IFXNotificationId * pId) = 0;

	virtual IFXRESULT IFXAPI  Initialize(IFXCoreServices * pCoreServices) = 0;

	virtual IFXRESULT IFXAPI  Reset() = 0;

	virtual IFXRESULT IFXAPI  Cleanup() = 0;

	virtual IFXRESULT IFXAPI  SubmitEvent(IFXNotificationInfo * pInfo) = 0;

	virtual IFXRESULT IFXAPI  SubmitError(IFXErrorInfo * pErrInfo) = 0;

	virtual IFXRESULT IFXAPI  SubmitEvent(IFXNotificationType type, IFXNotificationId id, U32 time, void * pUserData) = 0;

	virtual IFXRESULT IFXAPI  RegisterTask(IFXTask * pTask, IFXNotificationType type, IFXNotificationId id, IFXTaskHandle *pTaskHandle) = 0;

	virtual IFXRESULT IFXAPI  RegisterTask(IFXTask * pTask, IFXNotificationType type, IFXNotificationId id, void * pUserData, IFXUnknown *pObject, IFXTaskHandle *pTaskHandle) = 0;

	virtual IFXRESULT IFXAPI  UnregisterTask(IFXTaskHandle taskHandle) = 0;

	virtual IFXRESULT IFXAPI  GetTaskManager(IFXTaskManager ** ppTaskManager) = 0;
};

#endif
