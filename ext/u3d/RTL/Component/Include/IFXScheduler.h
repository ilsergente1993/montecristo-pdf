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

#ifndef IFXScheduler_h
#define IFXScheduler_h

#include "IFXCoreServices.h"
#include "IFXNotificationManager.h"
#include "IFXSchedulerTypes.h"
#include "IFXSimulationManager.h"
#include "IFXSystemManager.h"
#include "IFXTimeManager.h"
#include "IFXUnknown.h"
#include "IFXSceneGraph.h"

class IFXScheduler : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  GetNotificationManager(IFXNotificationManager **ppComponent) = 0;

	virtual IFXRESULT IFXAPI  GetTimeManager(IFXTimeManager **ppComponent) = 0;

	virtual IFXRESULT IFXAPI  GetSystemManager(IFXSystemManager **ppComponent) = 0;

	virtual IFXRESULT IFXAPI  GetSimulationManager(IFXSimulationManager **ppComponent) = 0;

	virtual IFXRESULT IFXAPI  AdvanceSimulationTimeTo(U32 newTime) = 0;

	virtual IFXRESULT IFXAPI  GetSimulationFrame(U32 * pFrameNumber) = 0;

	virtual IFXRESULT IFXAPI  GetSimulationState(BOOL *pState) = 0;

	virtual IFXRESULT IFXAPI  GetSimulationTime(U32 *pTime) = 0;

	virtual IFXRESULT IFXAPI  GetSimulationTimeDelta(U32 *pTime) = 0;

	virtual IFXRESULT IFXAPI  GetSystemTime(U32 *pTime) = 0;

	virtual IFXRESULT IFXAPI  ResetSimulation(void) = 0;

	virtual IFXRESULT IFXAPI  ResetSimulationTime(void) = 0;

	virtual IFXRESULT IFXAPI  NotifyPause(void) = 0;

	virtual IFXRESULT IFXAPI  SetSimulationState(BOOL running, BOOL auto_reset = FALSE) = 0;

	virtual IFXRESULT IFXAPI  AdvanceTo(U32 time) = 0;

	virtual IFXRESULT IFXAPI  Initialize(IFXCoreServices * pCoreServices) = 0;

	virtual IFXRESULT IFXAPI  GetCoreServices(IFXCoreServices **ppCoreServices) = 0;

	virtual IFXRESULT IFXAPI  Service() = 0;

	virtual IFXRESULT IFXAPI  Reset() = 0;

	virtual IFXRESULT IFXAPI  GetTaskManager(IFXTaskManager ** ppTaskManager) = 0;

	virtual IFXRESULT IFXAPI  GetNextTaskHandle(IFXTaskHandle * pTaskHandle) = 0;
};

IFXDEFINE_GUID(IID_IFXScheduler,
0x62a0a340, 0x556c, 0x11d3, 0xa9, 0x24, 0x0, 0xa0, 0xc9, 0x77, 0xeb, 0x2f);

#endif
