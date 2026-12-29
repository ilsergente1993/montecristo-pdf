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

#ifndef __IFXDATAPACKET_INTERFACES_H__
#define __IFXDATAPACKET_INTERFACES_H__
#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXDataPacket,
0xaa44881c, 0x50a7, 0x45fe, 0x99, 0x5d, 0x9b, 0xcd, 0xe8, 0x6c, 0x66, 0xc1);

#define IFX_E_DATAPACKET_INVALID_INDEX \
	MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_DATAPACKET, 0x0001)

#define IFX_E_DATAPACKET_ELEMENT_NOT_FOUND \
	MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_DATAPACKET, 0x0002)

#define IFX_E_DATAPACKET_NO_INTEREST_BIT_PROVIDED \
	MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_DATAPACKET, 0x0003)

#define IFX_W_DATAPACKET_DUPLICATE_ENTRY \
	MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_DATAPACKET, 0x0004)

#define IFX_E_DATAPACKET_LOCKED \
	MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_DATAPACKET, 0x0005)

class IFXDataPacket : virtual public IFXUnknown

{
public:

	virtual IFXRESULT IFXAPI  GetDataElementAspectBit( IFXREFGUID rInDataElementGUID,
	                                           U32&       ruOutBitField )=0;

	virtual IFXRESULT IFXAPI  GetDataElementIndex( IFXREFGUID rInDataElementGUID,
	                                       U32&       ruOutIndex )=0;

	virtual IFXRESULT IFXAPI  GetDataElement( U32    uInDataElementIndex,
	                                  void** ppOutDataElement )=0;

	virtual IFXRESULT IFXAPI  GetDataElement( U32       uInDataElementIndex,
	                                  IFXREFIID desiredInterface,
	                                  void**    ppOutDataElement )=0;

	virtual IFXRESULT IFXAPI  GetDataPacketSize( U32& ruOutNumberOfDataElements )=0;

	virtual IFXRESULT IFXAPI  GetDataElementGUID( U32       uInDataElementIndex,
	                                      IFXGUID*& rpOutDataElementGUID )=0;

};

#endif
