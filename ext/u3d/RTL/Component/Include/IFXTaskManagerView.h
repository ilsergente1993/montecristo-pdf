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
//	IFXTaskManagerView.h
//
//	DESCRIPTION
//		This module defines the IFXTaskManagerView class.  It is used to...
//
//	NOTES
//
//***************************************************************************

#ifndef __IFXTaskManagerView_H__
#define __IFXTaskManagerView_H__

#include "IFXUnknown.h"
#include "IFXCoreServices.h"

#include "IFXTaskManagerNode.h"

IFXDEFINE_GUID(IID_IFXTaskManagerView,
0x5d9997b3, 0xbc3a, 0x11d5, 0x9a, 0xe6, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

class IFXTaskManagerView : public IFXUnknown {
public:

	virtual IFXRESULT IFXAPI  Initialize(IFXCoreServices * pCoreServices) = 0;

	virtual IFXRESULT IFXAPI  GetCoreServices(IFXCoreServices ** ppCoreServices) = 0;

	virtual U32 IFXAPI  GetRefCount() = 0;

	virtual IFXRESULT IFXAPI  Reset() = 0;

	virtual IFXRESULT IFXAPI  SetAlloc(U32 n) = 0;

	virtual IFXRESULT IFXAPI  AddTask(IFXTaskManagerNode * pNode) = 0;

	virtual IFXRESULT IFXAPI  GetSize(U32 * pSize) = 0;

	virtual IFXRESULT IFXAPI  GetElementAt(U32 index, IFXTaskManagerNode ** ppNode) = 0;

	virtual IFXRESULT IFXAPI  ExecuteAll(IFXTaskData * pData, BOOL submitErrors) = 0;
};

#endif
