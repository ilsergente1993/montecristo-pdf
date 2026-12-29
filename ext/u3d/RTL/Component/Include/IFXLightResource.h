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

#ifndef __IFXLightResource_H__
#define __IFXLightResource_H__

#include "IFXMarkerX.h"

class IFXRenderLight;

IFXDEFINE_GUID(IID_IFXLightResource,
0x4517c9f4, 0xb31e, 0x11d3, 0x94, 0xb1, 0x0, 0xa0, 0xc9, 0xa0, 0xfb, 0xae);

class IFXLightResource : virtual public IFXMarkerX
{
public:

	enum LightType
	{
		AMBIENT,
		DIRECTIONAL,
		POINT,
		SPOT
	};

	enum LightAttributes
	{
		ENABLED   = 1,
		SPECULAR  = 1<<1,
		SPOTDECAY = 1<<2
	};

	enum LightAttenuationFactors
	{
		CONSTANT,
		LINEAR,
		QUADRADIC
	};

	virtual LightType IFXAPI GetType(                 void           )=0;

	virtual void        IFXAPI SetType(                 LightType u8In )=0;

	virtual U8     IFXAPI     GetAttributes(           void           )=0;

	virtual void        IFXAPI SetAttributes(           U8        uuIn )=0;

	virtual const IFXVector4&  IFXAPI GetColor(         void           )=0;

	virtual void        IFXAPI SetColor(                IFXVector4 vIn )=0;

	virtual F32         IFXAPI GetSpotAngle(            void           )=0;

	virtual void        IFXAPI SetSpotAngle(            F32       fIn  )=0;

	virtual IFXRESULT   IFXAPI GetAttenuation(          F32*      pOut )=0;

	virtual IFXRESULT   IFXAPI SetAttenuation(          F32*      pIn  )=0;

	virtual F32         IFXAPI GetIntensity(                           )=0;

	virtual IFXRESULT   IFXAPI SetIntensity(            F32       fIn  )=0;

	virtual F32         IFXAPI GetExtent(               void           )=0;

	virtual IFXRenderLight& GetRenderLight()=0;
};

#endif
