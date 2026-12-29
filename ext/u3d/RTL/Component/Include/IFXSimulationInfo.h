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

#ifndef __IFXSimulationInfo_H__
#define __IFXSimulationInfo_H__

#include "IFXUnknown.h"
#include "IFXTaskData.h"

IFXDEFINE_GUID(IID_IFXSimulationInfo,
0x76e95c87, 0xa633, 0x11d5, 0x9a, 0xe3, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

enum IFXSimulationMsg {
	IFXSimulationMsg_Nil = 0,
	IFXSimulationMsg_Query = 1,
	IFXSimulationMsg_Advance = 2
};

class IFXSimulationInfo : public IFXTaskData
{
public:

	virtual IFXRESULT IFXAPI SetPriority(U32 priority) = 0;

	virtual IFXRESULT IFXAPI GetPriority(U32 *pPriority) = 0;

	virtual IFXRESULT IFXAPI SetMsg(IFXSimulationMsg msg) = 0;

	virtual IFXSimulationMsg IFXAPI GetMsg() = 0;

	virtual IFXRESULT IFXAPI SetTimeInterval(U32 start, U32 end) = 0;

	virtual IFXRESULT IFXAPI GetTimeInterval(U32 * pBegin, U32 * pEnd) = 0;

	virtual IFXRESULT IFXAPI SetMaxTime(U32 maxTime) = 0;

	virtual U32 IFXAPI GetMaxTime() = 0;
};

#endif
