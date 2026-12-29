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

#ifndef __IFXUVMAPPER_INTERFACE_H__
#define __IFXUVMAPPER_INTERFACE_H__

#include "IFXUnknown.h"
#include "IFXUVGenerator.h"

IFXDEFINE_GUID(IID_IFXUVMapper,
0xa5f0e2c4, 0x188f, 0x11d4, 0xa1, 0x21, 0x0, 0xa0, 0xc9, 0xa0, 0xf9, 0x3b);

class IFXUVMapper : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Apply(	IFXMesh& pMesh,
								IFXUVMapParameters* pMapParams,
								IFXMatrix4x4* pModelMatrix,
								IFXMatrix4x4* pViewMatrix,
								const IFXLightSet* pLightSet)=0;
};

#endif
