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

#ifndef __IFXREADBUFFERX_H__
#define __IFXREADBUFFERX_H__

#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXReadBufferX,
0x99c40294, 0x24f5, 0x42b2, 0xb3, 0x42, 0x23, 0x7b, 0x45, 0xeb, 0xec, 0x9);

class IFXReadBufferX : virtual public IFXUnknown
{
public:

	virtual void IFXAPI  ReadX( U8* pBytes, U64 uPosition, U32 uCount, IFXRESULT& rWarningCode ) = 0;

	virtual void IFXAPI  GetTotalSizeX( U64& ruCount ) = 0;

	virtual void IFXAPI  GetAvailableSizeX( U64& ruCount ) = 0;
};

#define IFX_W_DATA_NOT_AVAILABLE	MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_READ_BUFFER, 0x0001 )
#define IFX_W_END_OF_FILE			MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_READ_BUFFER, 0x0002 )
#define IFX_W_READING_NOT_COMPLETE	MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_READ_BUFFER, 0x0003 )

#define IFX_E_END_OF_FILE			MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_READ_BUFFER, 0x0002 )
#define IFX_E_IO					MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_READ_BUFFER, 0x0003 )
#define IFX_E_BAD_FILENAME			MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_READ_BUFFER, 0x0004 )
#define IFX_E_READ_AHEAD_TO_FAR		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_READ_BUFFER, 0x0005 )

#endif
