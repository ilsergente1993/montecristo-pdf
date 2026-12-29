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

#ifndef __IFXMATERIALRESOURCE_H__
#define __IFXMATERIALRESOURCE_H__

#include "IFXUnknown.h"
#include "IFXVector4.h"
#include "IFXMarkerX.h"

IFXDEFINE_GUID(IID_IFXMaterialResource,
0xca165395, 0xb33d, 0x11d3, 0x94, 0xb1, 0x0, 0xa0, 0xc9, 0xa0, 0xfb, 0xae);

class IFXMaterialResource : virtual public IFXMarkerX
{
public:

	enum Attributes
	{
		AMBIENT      = 1,
		DIFFUSE      = 1<<1,
		SPECULAR     = 1<<2,
		EMISSIVE     = 1<<3,
		REFLECTIVITY = 1<<4,
		OPACITY      = 1<<5,

		ALL          = 0xFFFFFFFF,
		VALID        = 0x0000003F
	};

	virtual U32 IFXAPI GetAttributes(void)=0;

	virtual void IFXAPI SetAttributes(U32 uFlags)=0;

	virtual IFXRESULT IFXAPI GetAmbient(IFXVector4* pOutColor)=0;

	virtual IFXRESULT IFXAPI SetAmbient(IFXVector4 InColor)=0;

	virtual IFXRESULT IFXAPI GetDiffuse(IFXVector4* pOutColor)=0;

	virtual IFXRESULT IFXAPI SetDiffuse(IFXVector4 InColor)=0;

	virtual IFXRESULT IFXAPI GetSpecular(IFXVector4* pOutColor)=0;

	virtual IFXRESULT IFXAPI SetSpecular(IFXVector4 InColor)=0;

	virtual IFXRESULT IFXAPI GetEmission(IFXVector4* pOutColor)=0;

	virtual IFXRESULT IFXAPI SetEmission(IFXVector4 InColor)=0;

	virtual IFXRESULT IFXAPI GetOpacity(F32* pfOutOpacityFactor)=0;

	virtual IFXRESULT IFXAPI SetOpacity(F32 fInOpacityFactor)=0;

	virtual IFXRESULT IFXAPI GetTransparent(BOOL* pbOutTransparent)=0;

	virtual IFXRESULT IFXAPI SetTransparent(BOOL bInTransparent)=0;

	virtual IFXRESULT IFXAPI GetReflectivity(F32* pfOutReflectivity)=0;

	virtual IFXRESULT IFXAPI SetReflectivity(F32 fInReflectivityFactor)=0;
};

#endif
