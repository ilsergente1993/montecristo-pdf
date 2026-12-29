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

#ifndef __IFXErrorInfo_H__
#define __IFXErrorInfo_H__

#include "IFXUnknown.h"
#include "IFXTask.h"
#include "IFXSchedulerTypes.h"

class IFXErrorInfo : public IFXTaskData
{
public:

	virtual IFXRESULT IFXAPI  GetErrorTask(IFXTask ** ppTask) = 0;

	virtual IFXRESULT IFXAPI  SetErrorTask(IFXTask * pTask) = 0;

	virtual IFXRESULT IFXAPI  GetErrorTaskHandle(IFXTaskHandle *pTaskHandle) = 0;

	virtual IFXRESULT IFXAPI  SetErrorTaskHandle(IFXTaskHandle taskHandle) = 0;

	virtual IFXRESULT IFXAPI  GetErrorCode(IFXRESULT *pErrorCode) = 0;

	virtual IFXRESULT IFXAPI  SetErrorCode(IFXRESULT errorCode) = 0;
};

IFXDEFINE_GUID(IID_IFXErrorInfo,
			   0x76e95c84, 0xa633, 0x11d5, 0x9a, 0xe3, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

#endif
