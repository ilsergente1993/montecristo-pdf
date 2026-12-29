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

#ifndef IFXWRITEBUFFERX_H__
#define IFXWRITEBUFFERX_H__

#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXWriteBufferX,
0x42956896, 0x27ae, 0x47c6, 0x93, 0x84, 0xb, 0x9e, 0xec, 0xd6, 0x56, 0x92);

class IFXWriteBufferX : virtual public IFXUnknown
{
public:

	virtual void IFXAPI  WriteX( U8* pBytes, U64 uPosition, U32 uCount ) = 0;
};

#define IFX_E_WROTE_PAST_END		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_WRITE_BUFFER, 0x0001 )
#define IFX_E_IO_WRITE				MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_WRITE_BUFFER, 0x0002 )
#define IFX_E_STREAM_NOT_OPEN		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_WRITE_BUFFER, 0x0004 )
#define IFX_E_BAD_PARAMETER			MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_WRITE_BUFFER, 0x0008 )

#endif
