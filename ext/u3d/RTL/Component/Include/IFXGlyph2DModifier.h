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

#ifndef __IFXGLYPH2DMODIFIER_INTERFACES_H__
#define __IFXGLYPH2DMODIFIER_INTERFACES_H__

#include "IFXUnknown.h"
#include "IFXMatrix4x4.h"
#include "IFXSceneGraph.h"
#include "IFXModifier.h"
#include "IFXSimpleList.h"
#include "IFXGlyph2DCommands.h"

IFXDEFINE_GUID(IID_IFXGlyph2DModifier,
			   0x51f08bb2, 0x1bc0, 0x11d4, 0xa1, 0x21, 0x0, 0xa0, 0xc9, 0xa0, 0xf9, 0x3b);

class IFXGlyph2DModifier : virtual public IFXModifier
{
public:
	enum EIFXAttributes
	{
		BILLBOARD = 1,
		SINGLE_SHADER = 1 << 1
	};

	virtual IFXRESULT IFXAPI Initialize( F64 width, F64 spacing, F64 height )=0;

	virtual IFXRESULT IFXAPI  GetAttributes(U32* pGlyphAttributes)    = 0;

	virtual IFXRESULT IFXAPI  SetAttributes(U32 glyphAttributes)    = 0;

	virtual IFXRESULT IFXAPI StartPath()=0;

	virtual IFXRESULT IFXAPI LineTo(F64 fX, F64 fY)=0;

	virtual IFXRESULT IFXAPI MoveTo(F64 fX, F64 fY)=0;

	virtual IFXRESULT IFXAPI CurveTo(F64 fCx1, F64 fCy1, F64 fCx2, F64 fCy2, F64 fAx, F64 fAy)=0;

	virtual IFXRESULT IFXAPI EndPath()=0;

	virtual IFXRESULT IFXAPI StartGlyphString()=0;

	virtual IFXRESULT IFXAPI StartGlyph()=0;

	virtual IFXRESULT IFXAPI EndGlyph(F64 fWidth, F64 fHeight)=0;

	virtual IFXRESULT IFXAPI EndGlyphString()=0;

	virtual IFXRESULT IFXAPI GetBoundingBox(F64 pMin[3], F64 pMax[3])=0;

	virtual IFXRESULT IFXAPI GetCharIndex(U32 uPickedMeshIndex, I32 *pcharIndex)=0;

	virtual IFXRESULT IFXAPI GetGlyphCommandList(IFXSimpleList** ppGlyphList)=0;

	virtual IFXRESULT IFXAPI SetGlyphCommandList(IFXSimpleList* pGlyphList)=0;

	virtual const IFXVector4& IFXAPI GetBoundingSphere()=0;

	virtual IFXRESULT IFXAPI SetBoundingSphere(const IFXVector4& vInBoundingSphere)=0;

	virtual const IFXMatrix4x4& IFXAPI GetTransform()=0;

	virtual IFXRESULT IFXAPI SetTransform(const IFXMatrix4x4& offset)=0;

	virtual IFXMatrix4x4* IFXAPI GetViewTransform( void )=0;

	virtual IFXRESULT IFXAPI SetViewTransform( IFXMatrix4x4 transform )=0;
};

#endif
