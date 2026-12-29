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
//	IFXWriteManager.h
//
//	DESCRIPTION
//		This header defines the IFXWriteManager interface and the associated
//	interface identifier.
//
//	NOTES
//		The IFXWriteManager interface is supported by the CIFXWriteManager
//	object.  It's IFXCID is defined in IFXCoreCIDs.h and is named
//	CID_IFXWriteManager.
//***************************************************************************
#ifndef IFXWRITEMANAGER_H__
#define IFXWRITEMANAGER_H__

#include "IFXUnknown.h"
#include "IFXCoreServices.h"
#include "IFXWriteBuffer.h"
#include "IFXExportOptions.h"

IFXDEFINE_GUID(IID_IFXWriteManager,
0xc7c93f01, 0xd804, 0x11d3, 0xa9, 0x24, 0x0, 0xa0, 0xc9, 0x77, 0xeb, 0x2f);

class IFXWriteManager : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Initialize(IFXCoreServices *pCoreServices) = 0;

	virtual IFXRESULT IFXAPI  Write(IFXWriteBuffer *pWriteBuffer, IFXExportOptions exportOptions = IFXEXPORT_EVERYTHING ) = 0;

	virtual IFXRESULT IFXAPI  SetQualityFactor(U32 qualityFactor, IFXExportOptions module) = 0;
};

#endif
