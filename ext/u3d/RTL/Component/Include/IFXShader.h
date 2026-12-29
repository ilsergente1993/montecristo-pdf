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

#ifndef __IFXSHADER_H__
#define __IFXSHADER_H__

#include "IFXUnknown.h"

#include "IFXModifierDataPacket.h"
#include "IFXMarkerX.h"
#include "IFXRenderContext.h"
#include "IFXList.h"

IFXDEFINE_GUID(IID_IFXShader,
0xc941d4e1, 0xcf85, 0x11d3, 0x94, 0xbc, 0x0, 0xa0, 0xc9, 0xa0, 0xfb, 0xae);

class IFXLightSet;
class IFXFrustum;

class IFXShader : virtual public IFXMarkerX
{
public:
	enum IFXShaderOpacity
	{
		IFX_SHADER_OPACITY_FALSE,
		IFX_SHADER_OPACITY_TRUE,
		IFX_SHADER_OPACITY_DEPENDENT,

		IFX_SHADER_OPACITY_FORCE_32BIT = 0xFFFFFFFF
	};

	virtual IFXShaderOpacity IFXAPI Opacity()=0;

	struct IFXShadedElement
	{
		IFXModifierDataPacket* pDataPacket;
		U16                    u16Flags;

		U16                    u16DataElementIndex;

		U32                    uRenderableElementIndex;
		IFXMatrix4x4*          pfTransform;
		const IFXLightSet*     pLightSet;
		const IFXFrustum*      pFrustum;
	};

	virtual IFXList<IFXShadedElement>& IFXAPI ShadedElementList()=0;

	virtual IFXRESULT IFXAPI Render( IFXRenderContext& rRenderContext, U32 uRenderPass )=0;

	virtual U32 IFXAPI SetRenderPassFlags(U32 uFlags)=0;

	virtual U32 IFXAPI GetRenderPassFlags() const=0;
};

#endif
