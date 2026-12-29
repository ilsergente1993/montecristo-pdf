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

#ifndef IFXTaskData_H
#define IFXTaskData_H

#include "IFXUnknown.h"
#include "IFXCoreServices.h"
#include "IFXSchedulerTypes.h"

class IFXTaskManager;

IFXDEFINE_GUID(IID_IFXTaskData,
0x76e95c83, 0xa633, 0x11d5, 0x9a, 0xe3, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

class IFXTaskData : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Initialize(IFXCoreServices* pCoreServices) = 0;

	virtual IFXRESULT IFXAPI  GetCoreServices(IFXCoreServices** ppCoreServices) = 0;

	virtual IFXRESULT IFXAPI  SetOrigin(IFXUnknown* pObject) = 0;

	virtual IFXRESULT IFXAPI  GetOrigin(IFXUnknown** ppObject) = 0;

	virtual IFXRESULT IFXAPI  SetTaskManager(IFXTaskManager* pTaskManager) = 0;

	virtual IFXRESULT IFXAPI  GetTaskManager(IFXTaskManager** ppTaskManager) = 0;

	virtual IFXRESULT IFXAPI  SetTaskHandle(IFXTaskHandle taskHandle) = 0;

	virtual IFXRESULT IFXAPI  GetTaskHandle(IFXTaskHandle* pTaskHandle) = 0;

	virtual IFXRESULT IFXAPI  SetUserData(void* pUserData) = 0;

	virtual IFXRESULT IFXAPI  GetUserData(void** ppUserData) = 0;

	virtual IFXRESULT IFXAPI  SetTime(U32 time) = 0;

	virtual IFXRESULT IFXAPI  GetTime(U32* pTime) = 0;

	virtual IFXRESULT IFXAPI  GetSortKey(U32* pKey) = 0;

	virtual IFXRESULT IFXAPI  MatchPattern(IFXTaskData* pViewPattern, BOOL* pResult) = 0;
};

#endif
