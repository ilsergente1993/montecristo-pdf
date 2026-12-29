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

#ifndef __IFXIMAGECODEC_INTERFACES_H__
#define __IFXIMAGECODEC_INTERFACES_H__

#include "IFXUnknown.h"

#include "IFXDataBlockQueueX.h"
#include "IFXTextureObject.h"
#include "IFXCoreCIDs.h"
#include "IFXCoreServices.h"

IFXDEFINE_GUID(IID_IFXImageCodec,
0x50a6e475, 0x80a8, 0x4075, 0xac, 0x30, 0xea, 0x5f, 0xb0, 0x27, 0xf4, 0xc0);

class IFXImageCodec : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Initialize(void* pCallbacks, IFXCoreServices* pCoreServices)=0;

	virtual IFXRESULT IFXAPI  CompressImageToBlockQueue(
							IFXDataBlockQueueX* pDestinationQueueX,
							STextureSourceInfo* pImageInfo,
							void* pImage,
							U32 uPriority)=0;

	virtual IFXRESULT IFXAPI  DecompressBlockQueueToImage(
							IFXDataBlockQueueX* pSourceQueueX,
							STextureSourceInfo* pImageInfo,
							void** ppImage)=0;
};

#endif
