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

#ifndef __IFXClock_H__
#define __IFXClock_H__

#include "IFXUnknown.h"
#include "IFXCoreServices.h"

IFXDEFINE_GUID(IID_IFXClock,
0xad4a0946, 0xb21a, 0x11d5, 0x9a, 0xe4, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

#define IFX_CLOCK_NOTIFY_TIME_CHANGED 0x00000001

typedef U32 IFXTime;

class IFXClock : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Initialize(IFXCoreServices *pCoreServices) = 0;

	virtual IFXRESULT IFXAPI Reset() = 0;

	virtual void IFXAPI NotifyPause() = 0;

	virtual void IFXAPI Update() = 0;

	virtual void IFXAPI IncrementFrame() = 0;

	virtual void IFXAPI AdvanceTo(IFXTime newtime) = 0;

	virtual void IFXAPI AdvanceToEnd() = 0;

	virtual void IFXAPI JumpForward(IFXTime newtime) = 0;

	virtual void IFXAPI SetRunning(BOOL newstate) = 0;

	virtual void IFXAPI SetAuto(BOOL newstate) = 0;

	virtual BOOL IFXAPI IsRunning() = 0;

	virtual IFXTime IFXAPI GetSystemTime() = 0;

	virtual IFXRESULT IFXAPI GetSystemTime64(IFXTime * pHigh, IFXTime * pLow) = 0;

	virtual IFXTime IFXAPI GetSimulationTime() = 0;

	virtual IFXRESULT IFXAPI GetSimulationTime64(IFXTime * pHigh, IFXTime * pLow) = 0;

	virtual IFXTime IFXAPI GetSimulationTimeDelta() = 0;

	virtual IFXTime IFXAPI GetCurrentFrame() = 0;

	virtual IFXTime IFXAPI GetFrameStart() = 0;

	virtual IFXTime IFXAPI GetFrameEnd() = 0;
};

#endif
