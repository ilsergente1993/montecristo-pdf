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

#ifndef IFXBITSTREAMCOMPRESSEDX_H__
#define IFXBITSTREAMCOMPRESSEDX_H__

#include "IFXBitStreamX.h"

IFXDEFINE_GUID(IID_IFXBitStreamCompressedX,
0x8f594846, 0xc215, 0x48d5, 0xa2, 0x8c, 0xd1, 0xce, 0x3b, 0x8f, 0xa, 0x48);

class IFXBitStreamCompressedX : public IFXBitStreamX
{
public:

	virtual void IFXAPI  WriteCompressedU32X(U32 Context, U32 Value) = 0;

	virtual void IFXAPI  WriteCompressedU16X(U32 Context, U16 Value) = 0;

	virtual void IFXAPI  WriteCompressedU8X(U32 Context, U8 Value) = 0;

	virtual void IFXAPI  ReadCompressedU32X(U32 Context, U32& rValue) = 0;

	virtual void IFXAPI  ReadCompressedU16X(U32 Context, U16& rValue) = 0;

	virtual void IFXAPI  ReadCompressedU8X(U32 Context, U8& rValue) = 0;

	virtual void IFXAPI  SetNoCompressionMode(BOOL isNoCompression) = 0;

	virtual void IFXAPI  SetElephantX(U32 uElephant) = 0;
};

#endif
