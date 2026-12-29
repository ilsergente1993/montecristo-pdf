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
//	IFXSchedulerInfo.h
//
//	DESCRIPTION
//		This module defines the IFXSchedulerInfo class.  It is used to...
//
//	NOTES
//
//***************************************************************************

#ifndef __IFXSchedulerInfo_H__
#define __IFXSchedulerInfo_H__

#include "IFXUnknown.h"
#include "IFXTaskData.h"

IFXDEFINE_GUID(IID_IFXSchedulerInfo,
0x76e95c86, 0xa633, 0x11d5, 0x9a, 0xe3, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

class IFXSchedulerInfo : public IFXTaskData {
public:

	virtual IFXRESULT IFXAPI  SetPriority(U32 priority) = 0;

	virtual IFXRESULT IFXAPI  GetPriority(U32 *pPriority) = 0;
};

#endif
