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

#ifndef __IFXLIGHTSET_H__
#define __IFXLIGHTSET_H__

#include "IFXUnknown.h"
#include "IFXSpatial.h"
#include "IFXLight.h"

IFXDEFINE_GUID(IID_IFXLightSet,
0x9acd7e3, 0x5816, 0x42b6, 0x98, 0xe4, 0x20, 0x29, 0x2b, 0xe4, 0xf8, 0x6c);

class IFXLightSet : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Set( U32 uInCount, SPATIALINSTANCE_LIST** ppInLights )          =0;

	virtual IFXRESULT IFXAPI  Append( U32 uInCount, SPATIALINSTANCE_LIST** ppInLights )       =0;

	virtual U32       IFXAPI  GetNumLights( void ) const                            =0;

	virtual IFXRESULT IFXAPI  GetLight( U32 uLightIndex, IFXLight*& rpOutLight, U32& lightInstance ) const =0;
};

#endif
