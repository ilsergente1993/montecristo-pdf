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

#ifndef IFXConnectionServer_h
#define IFXConnectionServer_h

#include "IFXUnknown.h"

class IFXConnectionServer : public IFXUnknown
{
	public:

		virtual	IFXRESULT IFXAPI 	SetReference( IFXUnknown* pUnknown ) = 0;
};

IFXDEFINE_GUID(IID_IFXConnectionServer,
0xf8e071bb, 0x3b56, 0x4747, 0xb3, 0xe8, 0xe5, 0x29, 0x7d, 0x12, 0x16, 0xd9);

#endif
