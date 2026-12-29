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
//	IFXSystemManager.h
//
//	DESCRIPTION
//		This module defines the IFXSystemManager class.
//
//
//	NOTES
//
//***************************************************************************

#ifndef __IFXSystemManager_H__
#define __IFXSystemManager_H__

#include "IFXUnknown.h"
#include "IFXCoreServices.h"

#include "IFXTask.h"
#include "IFXTaskManager.h"

IFXDEFINE_GUID(IID_IFXSystemManager,
0xad4a0944, 0xb21a, 0x11d5, 0x9a, 0xe4, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

class IFXSystemManager : public IFXTask {
public:

	virtual IFXRESULT IFXAPI  Initialize(IFXCoreServices *) = 0;

	virtual IFXRESULT IFXAPI  Reset() = 0;

	virtual IFXRESULT IFXAPI  GetTaskManager(IFXTaskManager ** ppTaskManager) = 0;

	virtual IFXRESULT IFXAPI  RegisterTask(IFXTask *pTask, U32 priority, void * pUserData, IFXTaskHandle * pTaskHandle) = 0;

	virtual IFXRESULT IFXAPI  UnregisterTask(IFXTaskHandle taskHandle) = 0;
};

#endif
