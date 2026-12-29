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

#ifndef IFXConnection_h
#define IFXConnection_h

#include "IFXUnknown.h"

class IFXConnection : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  GetReference(
		IFXREFIID rInterfaceId,
		void**    ppInterface ) = 0;
};

IFXDEFINE_GUID(IID_IFXConnection,
			   0x80c89a27, 0xeda5, 0x4469, 0xac, 0xb2, 0x2f, 0x37, 0xd1, 0x5d, 0xc5, 0xa2);

#define IFX_E_CONNECTION_SEVERED        MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_GENERIC, 0x0022 )

#endif
