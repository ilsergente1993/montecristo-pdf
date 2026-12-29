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
//	IFXTask.h
//
//	DESCRIPTION
//		This module defines the IFXTask class.
//
//	NOTES
//
//***************************************************************************

#ifndef __IFXTask_H__
#define __IFXTask_H__

#include "IFXTaskData.h"
#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXTask,
0x76e95c82, 0xa633, 0x11d5, 0x9a, 0xe3, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

class IFXTask : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Execute(IFXTaskData * pTaskData) = 0;

};

class IFXScheduler;

#endif
