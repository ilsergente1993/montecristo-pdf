//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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

#ifndef IFXSHADINGMODIFIER_H
#define IFXSHADINGMODIFIER_H

#include "IFXUnknown.h"
#include "IFXModifier.h"
#include "IFXShaderList.h"

IFXDEFINE_GUID(IID_IFXShadingModifier,
			   0xfea5d3c8, 0x4bf4, 0x4735, 0xad, 0x2b, 0xa9, 0x4e, 0xcb, 0x5e, 0xa4, 0x4a);

class IFXShadingModifier : virtual public IFXModifier
{
public:

	enum EIFXAttributes
	{
		MESH = 1,
		LINE = 1 << 1,
		POINT = 1 << 2,
		GLYPH = 1 << 3
	};

	virtual IFXRESULT IFXAPI  GetEnable     (BOOL* pbEnable)   = 0;

	virtual IFXRESULT IFXAPI  SetEnable     (BOOL  bEnable)    = 0;

	virtual IFXRESULT IFXAPI  GetElementShaderList( U32 uInElement, IFXShaderList** out_ppShaderList )    = 0;

	virtual IFXRESULT IFXAPI  SetElementShaderList( U32 uInElement, IFXShaderList* in_pShaderList, BOOL isValid = TRUE )    = 0;

	virtual IFXRESULT IFXAPI GetShaderDataArray(IFXShaderList*** pShaderArray)    = 0;

	virtual IFXRESULT IFXAPI  GetAttributes(U32* pShadingAttributes)    = 0;

	virtual IFXRESULT IFXAPI  SetAttributes(U32 shadingAttributes)    = 0;

	virtual IFXRESULT IFXAPI  GetSize(U32* size)    = 0;
};

#endif
