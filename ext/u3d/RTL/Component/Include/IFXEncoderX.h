//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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

#ifndef IFXENCODERX_H__
#define IFXENCODERX_H__

#include "IFXString.h"
#include "IFXDataBlockQueueX.h"
#include "IFXCoreServices.h"

IFXDEFINE_GUID(IID_IFXEncoderX,
0x53b8214d, 0xe3fb, 0x4207, 0xb6, 0xe4, 0x1d, 0x3f, 0xf9, 0x6d, 0x33, 0x0);

class  IFXEncoderX : virtual public IFXUnknown
{
public:

	virtual void IFXAPI  SetObjectX(IFXUnknown &rObject) = 0;

	virtual void IFXAPI  InitializeX(IFXCoreServices &rCoreServices) = 0;

	virtual void IFXAPI  EncodeX(IFXString &rName, IFXDataBlockQueueX &rDataBlockQueue, F64 units = 1.0f ) = 0;
};

#endif
