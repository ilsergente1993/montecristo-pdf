//***************************************************************************
//
//  Copyright (c) 2001 - 2006 Intel Corporation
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

#ifndef __IFXAUTHORLINESET_H__
#define __IFXAUTHORLINESET_H__

#include "IFXUnknown.h"
#include "IFXString.h"
#include "IFXVector4.h"
#include "IFXAuthor.h"
#include "IFXLine.h"

IFXDEFINE_GUID(IID_IFXAuthorLineSet,
0xee58fc2f, 0x652a, 0x425a, 0x80, 0x97, 0xde, 0xc7, 0x98, 0xcc, 0xd9, 0x87);

enum IFXLINESET_FLAGS
{
	IFXLINESET_UNDEFINED			= 0x00000000,
	IFXLINESET_ALLOCATED			= 0x00000004,
	IFXLINESET_WANTATTRIBUTEMAPS	= 0x00000010,
	IFXLINESET_FORCEDWORD			= 0x7FFFFFFF
};

#define IFX_E_AUTHOR_LINESET_LOCKED \
				MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_AUTHORGEOM, 0x01)
#define IFX_E_AUTHOR_LINESET_NOT_LOCKED \
				MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_AUTHORGEOM, 0x02)

struct IFXAuthorLineSetDesc
{
	U32	m_numLines;
	U32	m_numPositions;
	U32	m_numNormals;
	U32	m_numDiffuseColors;
	U32	m_numSpecularColors;
	U32	m_numTexCoords;
	U32	m_numMaterials;

	IFXAuthorLineSetDesc()
	{
		m_numLines  		= U32(-1);
		m_numPositions		= U32(-1);
		m_numNormals		= U32(-1);
		m_numDiffuseColors	= U32(-1);
		m_numSpecularColors	= U32(-1);
		m_numTexCoords		= U32(-1);
		m_numMaterials		= U32(-1);
	}
};

class IFXAuthorLineSet : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Allocate(const IFXAuthorLineSetDesc* pLineDesc)	= 0;

	virtual IFXRESULT IFXAPI  Reallocate(const IFXAuthorLineSetDesc* pLineDesc) = 0;

	virtual IFXRESULT IFXAPI  Deallocate()  = 0;

	virtual IFXRESULT IFXAPI  Copy(IFXREFIID interfaceID, void** ppNewAuthorLineSet)= 0;

	virtual IFXAuthorLineSetDesc* IFXAPI GetLineSetDesc()	= 0;

	virtual IFXRESULT IFXAPI  SetLineSetDesc(const IFXAuthorLineSetDesc* pLineSetDesc)= 0;

	virtual IFXAuthorLineSetDesc* IFXAPI GetMaxLineSetDesc()				= 0;

	virtual IFXRESULT IFXAPI  GetNumAllocatedTexLineLayers(U32* pLayers) = 0;

	virtual IFXRESULT IFXAPI  GetPositionLines(IFXU32Line** ppPositionLine)	= 0;

	virtual IFXRESULT IFXAPI  GetNormalLines(IFXU32Line** ppNormalLine)		= 0;

	virtual IFXRESULT IFXAPI  GetDiffuseLines(IFXU32Line** ppDiffuseLine)		= 0;

	virtual IFXRESULT IFXAPI  GetSpecularLines(IFXU32Line** ppSpecularLine)	= 0;

	virtual	IFXRESULT IFXAPI  GetTexCoordsLines (IFXU32Line** ppTexCoordLines) = 0;

	virtual	IFXRESULT IFXAPI  GetMaterialsLines (U32** ppMaterialLines) = 0;

	virtual IFXRESULT IFXAPI  GetPositionLine(U32 index, IFXU32Line* pPositionLine)	= 0;

	virtual IFXRESULT IFXAPI  SetPositionLine(
										U32 index,
										const IFXU32Line* pPositionLine) = 0;

	virtual IFXRESULT IFXAPI  GetNormalLine(U32 index, IFXU32Line* pNormalLine)	= 0;

	virtual IFXRESULT IFXAPI  SetNormalLine(U32 index, const IFXU32Line* pNormalLine) = 0;

	virtual IFXRESULT IFXAPI  GetDiffuseLine(U32 index,	IFXU32Line* pDiffuseLine) = 0;

	virtual IFXRESULT IFXAPI  SetDiffuseLine(U32 index,	const IFXU32Line* pDiffuseLine)	= 0;

	virtual IFXRESULT IFXAPI  GetSpecularLine(U32 index, IFXU32Line* pSpecularLine)	= 0;

	virtual IFXRESULT IFXAPI  SetSpecularLine(U32 index, const IFXU32Line* pSpecularLine) = 0;

	virtual IFXRESULT IFXAPI  GetMaterials(IFXAuthorMaterial** ppMaterials) = 0;

	virtual IFXRESULT IFXAPI  GetLineMaterials(U32** ppLineMaterials) = 0;

	virtual IFXRESULT IFXAPI GetMaterial( U32 index, IFXAuthorMaterial* pMaterial)	= 0;

	virtual IFXRESULT IFXAPI SetMaterial(
									U32 index,
									const IFXAuthorMaterial* pMaterial) = 0;

	virtual IFXRESULT IFXAPI  GetTexLines(U32 index, IFXU32Line** ppTexLines) = 0;

	virtual IFXRESULT IFXAPI  GetPositions (IFXVector3** ppPositions) = 0;

	virtual IFXRESULT IFXAPI  GetNormals(IFXVector3** ppNormals) = 0 ;

	virtual IFXRESULT IFXAPI  GetTexCoords(IFXVector4** ppTexCoords) = 0;

	virtual IFXRESULT IFXAPI  GetDiffuseColors(IFXVector4** ppDiffuseColors) = 0;

	virtual IFXRESULT IFXAPI  GetSpecularColors(IFXVector4** ppSpecularColor) = 0;

	virtual IFXRESULT IFXAPI  GetPosition(U32 index,IFXVector3* pVector3)= 0;

	virtual IFXRESULT IFXAPI  SetPosition(U32 index,const IFXVector3* pVector3)= 0;

	virtual IFXRESULT IFXAPI  GetNormal(U32 index, IFXVector3* pVector3)= 0;

	virtual IFXRESULT IFXAPI  SetNormal(U32 index, const IFXVector3* pVector3)= 0;

	virtual IFXRESULT IFXAPI  GetDiffuseColor(U32 index, IFXVector4* pColor)= 0;

	virtual IFXRESULT IFXAPI  SetDiffuseColor(U32 index, IFXVector4* pColor)= 0;

	virtual IFXRESULT IFXAPI  GetSpecularColor(U32 index, IFXVector4* pColor)= 0;

	virtual IFXRESULT IFXAPI  SetSpecularColor(U32 index, IFXVector4* pColor)= 0;

	virtual IFXRESULT IFXAPI GetTexLine(
									U32 layer,
									U32 index,
									IFXU32Line* pTextureLine) = 0;

	virtual IFXRESULT IFXAPI  SetTexLine(
								U32 layer,
								U32 index,
								const IFXU32Line* pTextureLine)	= 0;

	virtual IFXRESULT IFXAPI GetTexCoord(U32 index, IFXVector4* pVector4) = 0;

	virtual IFXRESULT IFXAPI  SetTexCoord(U32 index, const IFXVector4* pVector4) = 0;

	virtual IFXRESULT IFXAPI GetLineMaterial(U32 index, U32* pLineMaterial) = 0;

	virtual IFXRESULT IFXAPI SetLineMaterial(U32 index, U32 lineMaterialID)= 0;

	virtual IFXVector4 IFXAPI CalcBoundSphere()=0;
};

#endif
