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

#ifndef __IFXREADBUFFER_H__
#define __IFXREADBUFFER_H__

#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXReadBuffer,
0xdec1b7a3, 0x3dc7, 0x11d3, 0x81, 0xf4, 0x0, 0x4, 0xac, 0x2e, 0xdb, 0xcd);

class IFXReadBuffer : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Read( U8* pBytes, U64 position, U32 count ) = 0;

	virtual IFXRESULT IFXAPI  GetTotalSize( U64* pCount ) = 0;

	virtual IFXRESULT IFXAPI  GetAvailableSize( U64* pCount ) = 0;
};

#define IFX_W_DATA_NOT_AVAILABLE	MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_READ_BUFFER, 0x0001 )
#define IFX_W_END_OF_FILE			MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_READ_BUFFER, 0x0002 )
#define IFX_W_READING_NOT_COMPLETE	MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_READ_BUFFER, 0x0003 )

#define IFX_E_END_OF_FILE			MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_READ_BUFFER, 0x0002 )
#define IFX_E_IO					MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_READ_BUFFER, 0x0003 )
#define IFX_E_BAD_FILENAME			MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_READ_BUFFER, 0x0004 )
#define IFX_E_READ_AHEAD_TO_FAR		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_READ_BUFFER, 0x0005 )

#endif
