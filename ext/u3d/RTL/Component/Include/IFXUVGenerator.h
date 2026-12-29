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

#ifndef __IFXUVGENERATOR_H__
#define __IFXUVGENERATOR_H__

#include "IFXUnknown.h"
#include "IFXMatrix4x4.h"
#include "IFXEnums.h"

class IFXLightSet;
class IFXMesh;

IFXDEFINE_GUID(IID_IFXUVGenerator,
0xe1969931, 0xb25d, 0x11d3, 0xa0, 0xeb, 0x0, 0xa0, 0xc9, 0xa0, 0xf9, 0x3b);

class IFXUVMapParameters
{
public:
	IFXenum				eWrapMode;
	IFXenum				eOrientation;
	IFXenum				uTextureLayer;
	IFXMatrix4x4		mWrapTransformMatrix;
	F32					fShininess;

	IFXUVMapParameters()
	{
		Reset();
	}

	void Reset()
	{
		eWrapMode = 0xffffffff;
		eOrientation = 0xffffffff;
		uTextureLayer = IFX_MAX_TEXUNITS;
		mWrapTransformMatrix.Reset();
		fShininess = 0;
	}
};

class IFXUVGenerator : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Generate(	IFXMesh& pMesh,
								IFXUVMapParameters* pMapParams,
								IFXMatrix4x4* pModelMatrix,
								IFXMatrix4x4* pViewMatrix,
								const IFXLightSet* pLightSet )=0;
};

#endif
