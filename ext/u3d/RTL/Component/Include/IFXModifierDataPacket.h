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

#ifndef IFXMODIFIERDATAPACKET_H
#define IFXMODIFIERDATAPACKET_H

#include "IFXDataPacket.h"
#include "IFXModifierDataElementIter.h"

class IFXModifierChain;

IFXDEFINE_GUID(IID_IFXModifierDataPacket,
0x199be61c, 0x5ea, 0x4e97, 0xb1, 0xf6, 0x3a, 0x6f, 0x2a, 0x8, 0x8d, 0x16);

#define IFX_E_MODIFIER_DATAPACKET_ENTRY_CONSUMED \
	MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_MODIFIER_DATAPACKET, 0X0001)

struct IFXDidEntry
{
	IFXDID Did;
	U32 Flags;
};

class IFXModifierDataPacket : virtual public IFXDataPacket

{
public:

	virtual IFXRESULT IFXAPI  InvalidateDataElement( U32 inInvalidDataElementIndex )=0;

	virtual IFXRESULT IFXAPI  DataElementIsValid(
											U32   inDataElementIndex,
											BOOL& rbOutIsValid )=0;

	virtual IFXRESULT IFXAPI  GetDataElementChangeCount(
											U32  inDataElementIndex,
											U32& rOutChangeCount )=0;

	virtual IFXRESULT IFXAPI  GetModifierChain(IFXModifierChain** ppOutModChain) = 0;

	virtual IFXRESULT IFXAPI  GetChainIndex(U32* pOutChainIndex) = 0;

	virtual IFXRESULT IFXAPI  GetIterator(
									U32 inFlags,
									IFXModifierDataElementIterator** ppOutIter) = 0;

};

#endif
