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

#ifndef __IFXLIGHT_H__
#define __IFXLIGHT_H__

#include "IFXNode.h"
#include "IFXLightResource.h"

class IFXRenderContext;

IFXDEFINE_GUID(IID_IFXLight,
0x4517c9f4, 0xb31e, 0x11d3, 0x94, 0xb1, 0x0, 0xa0, 0xc9, 0xa0, 0xfb, 0xae);

class IFXLight : virtual public IFXNode,
                 virtual public IFXSpatial
{
public:

	virtual void IFXAPI  Disable(IFXRenderContext* pRenderContext, U32 uInLightID)=0;

	virtual void IFXAPI  Enable( IFXRenderContext* pRenderContext, U32* puInLightID, U32 lightInstance)=0;

	virtual IFXLightResource* IFXAPI GetLightResource( void )=0;
	virtual IFXRESULT IFXAPI  GetLightResourceID(U32*)=0;
	virtual IFXRESULT IFXAPI  SetLightResourceID(U32)=0;
};

#endif
