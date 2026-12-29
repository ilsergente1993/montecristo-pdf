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

#ifndef IFXDATABLOCKQUEUEX_H__
#define IFXDATABLOCKQUEUEX_H__

#include "IFXUnknown.h"
#include "IFXDataBlockX.h"

IFXDEFINE_GUID(IID_IFXDataBlockQueueX,
0x20dc6261, 0xef33, 0x4352, 0x9b, 0x4b, 0x8d, 0x23, 0x13, 0x65, 0x3c, 0xaa);

class IFXDataBlockQueueX : public IFXUnknown
{
public:

	virtual void IFXAPI  ClearX() = 0;

	virtual void IFXAPI  GetNextBlockX(IFXDataBlockX*& rpDataBlockX, BOOL& rbDone) = 0;

	virtual void IFXAPI  PeekNextBlockX(IFXDataBlockX*& rpDataBlockX) = 0;

	virtual void IFXAPI  AppendBlockX(IFXDataBlockX& rDataBlockX) = 0;

	virtual void IFXAPI  CopyX(IFXDataBlockQueueX*& rpDataBlockQueueX) = 0;
};

#endif
