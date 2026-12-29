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

#ifndef __IFXRESOURCECLIENT_INTERFACE_H__
#define __IFXRESOURCECLIENT_INTERFACE_H__

#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXResourceClient,
0x39f641bc, 0xebde, 0x4e1f, 0xbc, 0x6e, 0x2d, 0x2d, 0x2f, 0xf1, 0x67, 0xd4);

class IFXResourceClient : virtual public IFXUnknown

{
public:
	virtual U32       IFXAPI  GetResourcePalette( void )=0;

	virtual U32       IFXAPI  GetResourceIndex( void )=0;

	virtual IFXRESULT IFXAPI  SetResourceIndex( U32 uInEntryIndex )=0;

};

#endif
