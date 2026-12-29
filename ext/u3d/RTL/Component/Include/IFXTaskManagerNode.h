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

#ifndef __IFXTaskManagerNode_H__
#define __IFXTaskManagerNode_H__

#include "IFXUnknown.h"
#include "IFXSchedulerTypes.h"
#include "IFXCoreServices.h"

#include "IFXTask.h"

class IFXTaskManager;

IFXDEFINE_GUID(IID_IFXTaskManagerNode,
0x5d9997b1, 0xbc3a, 0x11d5, 0x9a, 0xe6, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

class IFXTaskManagerNode : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Initialize(IFXCoreServices * pCoreServices) = 0;

	virtual IFXRESULT IFXAPI GetCoreServices(IFXCoreServices ** ppCoreServices) = 0;

	virtual IFXRESULT IFXAPI Reset() = 0;

	virtual IFXRESULT IFXAPI GetPriority(U32 * pPriority) = 0;

	virtual IFXRESULT IFXAPI SetPriority(U32 priority) = 0;

	virtual IFXRESULT IFXAPI GetEnabled(BOOL * pEnabled) = 0;

	virtual IFXRESULT IFXAPI SetEnabled(BOOL enabled) = 0;

	virtual IFXRESULT IFXAPI GetMarkForDelete(BOOL *pFlag) = 0;

	virtual IFXRESULT IFXAPI SetMarkForDelete(BOOL flag) = 0;

	virtual IFXRESULT IFXAPI GetTaskHandle(IFXTaskHandle * pTaskHandle) = 0;

	virtual IFXRESULT IFXAPI SetTask(IFXTask * pTask) = 0;

	virtual IFXRESULT IFXAPI GetTask(IFXTask ** ppTask) = 0;

	virtual IFXRESULT IFXAPI SetTaskData(IFXTaskData * pTaskData) = 0;

	virtual IFXRESULT IFXAPI GetTaskData(IFXTaskData ** ppTaskData) = 0;

	virtual IFXRESULT IFXAPI Execute(IFXTaskData * pTaskData) = 0;

	virtual IFXRESULT IFXAPI MatchPattern(IFXTaskData * pEvent, BOOL * pResult) = 0;

	virtual IFXRESULT IFXAPI SetTaskManager(IFXTaskManager * pTaskManager) = 0;

	virtual IFXRESULT IFXAPI GetTaskManager(IFXTaskManager ** ppTaskManager) = 0;

	virtual IFXRESULT IFXAPI SetNext(IFXTaskManagerNode * pSetNext) = 0;

	virtual IFXRESULT IFXAPI SetPrev(IFXTaskManagerNode * pSetPrev) = 0;

	virtual IFXTaskManagerNode* IFXAPI GetNext_NoAddRef() = 0;

	virtual IFXTaskManagerNode* IFXAPI GetPrev_NoAddRef() = 0;
};

#endif
