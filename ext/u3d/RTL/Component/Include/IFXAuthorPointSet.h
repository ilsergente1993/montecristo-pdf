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

#ifndef IFXAuthorPointSet_H
#define IFXAuthorPointSet_H

#include "IFXUnknown.h"
#include "IFXVector4.h"
#include "IFXAuthor.h"

IFXDEFINE_GUID(IID_IFXAuthorPointSet,
0x3abea6bb, 0xfa68, 0x43d3, 0xb5, 0xd3, 0xe0, 0xa, 0xa3, 0x89, 0xa9, 0x9);

struct IFXAuthorPointSetDesc
{
	U32	m_numPoints;
	U32	m_numPositions;
	U32	m_numNormals;
	U32	m_numDiffuseColors;
	U32	m_numSpecularColors;
	U32	m_numTexCoords;
	U32	m_numMaterials;

	IFXAuthorPointSetDesc()
	{
		m_numPoints  		= U32(-1);
		m_numPositions		= U32(-1);
		m_numNormals		= U32(-1);
		m_numDiffuseColors	= U32(-1);
		m_numSpecularColors	= U32(-1);
		m_numTexCoords		= U32(-1);
		m_numMaterials		= U32(-1);
	}
};

class IFXAuthorPointSet : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Allocate(const IFXAuthorPointSetDesc* pPointDesc) = 0;

	virtual IFXRESULT IFXAPI Reallocate(const IFXAuthorPointSetDesc* pPointDesc) = 0;

	virtual IFXRESULT IFXAPI Deallocate()  = 0;

	virtual IFXRESULT IFXAPI Copy(IFXREFIID interfaceID, void** ppNewAuthorPointSet)= 0;

	virtual IFXAuthorPointSetDesc* IFXAPI GetPointSetDesc()	= 0;

	virtual IFXRESULT IFXAPI SetPointSetDesc(
									const IFXAuthorPointSetDesc* pPointSetDesc)= 0;

	virtual IFXAuthorPointSetDesc* IFXAPI GetMaxPointSetDesc()				= 0;

	virtual IFXRESULT IFXAPI GetNumAllocatedTexPointLayers(U32* pLayers) = 0;

	virtual IFXRESULT IFXAPI GetPositionPoints(U32** ppPositionPoint)	= 0;

	virtual IFXRESULT IFXAPI GetNormalPoints(U32** ppNormalPoint)		= 0;

	virtual IFXRESULT IFXAPI GetDiffusePoints(U32** ppDiffusePoint)		= 0;

	virtual IFXRESULT IFXAPI GetSpecularPoints(U32** ppSpecularPoint)	= 0;

	virtual	IFXRESULT IFXAPI GetTexCoordsPoints (U32** ppTexCoordPoints) = 0;

	virtual	IFXRESULT IFXAPI GetMaterialsPoints (U32** ppMaterialPoints) = 0;

	virtual IFXRESULT IFXAPI GetPositionPoint(U32 index, U32* pPositionPoint) = 0;

	virtual IFXRESULT IFXAPI SetPositionPoint(U32 index, const U32* pPositionPoint)	= 0;

	virtual IFXRESULT IFXAPI GetNormalPoint(U32 index, U32* pNormalPoint) = 0;

	virtual IFXRESULT IFXAPI SetNormalPoint(U32 index, const U32* pNormalPoint)	= 0;

	virtual IFXRESULT IFXAPI GetDiffusePoint(U32 index,	U32* pDiffusePoint)	= 0;

	virtual IFXRESULT IFXAPI SetDiffusePoint(U32 index,	const U32* pDiffusePoint) = 0;

	virtual IFXRESULT IFXAPI GetSpecularPoint(U32 index, U32* pSpecularPoint) = 0;

	virtual IFXRESULT IFXAPI SetSpecularPoint(U32 index, const U32* pSpecularPoint)	= 0;

	virtual IFXRESULT IFXAPI GetMaterials(IFXAuthorMaterial** ppMaterials)= 0;

	virtual IFXRESULT IFXAPI GetPointMaterials(U32** ppPointMaterials)= 0;

	virtual IFXRESULT IFXAPI GetMaterial(	U32 index,
									IFXAuthorMaterial* pMaterial)	= 0;

	virtual IFXRESULT IFXAPI SetMaterial(	U32 index,
									const IFXAuthorMaterial* pMaterial) = 0;

	virtual IFXRESULT IFXAPI GetTexPoints(U32, U32**) = 0;
	virtual IFXRESULT IFXAPI GetPositions (IFXVector3** ) = 0;
	virtual IFXRESULT IFXAPI GetNormals(IFXVector3** ) = 0 ;
	virtual IFXRESULT IFXAPI GetTexCoords(IFXVector4** ) = 0;
	virtual IFXRESULT IFXAPI GetDiffuseColors(IFXVector4**) = 0;
	virtual IFXRESULT IFXAPI GetSpecularColors(IFXVector4** ) = 0;

	virtual IFXRESULT IFXAPI GetPosition(U32 index,IFXVector3* pVector3)= 0;

	virtual IFXRESULT IFXAPI SetPosition(U32 index,const IFXVector3* pVector3)= 0;

	virtual IFXRESULT IFXAPI GetNormal(U32 index, IFXVector3* pVector3)= 0;

	virtual IFXRESULT IFXAPI SetNormal(U32 index, const IFXVector3* pVector3)= 0;

	virtual IFXRESULT IFXAPI GetDiffuseColor(U32 index, IFXVector4* pColor)= 0;

	virtual IFXRESULT IFXAPI SetDiffuseColor(U32 index, IFXVector4* pColor)= 0;

	virtual IFXRESULT IFXAPI GetSpecularColor(U32 index, IFXVector4* pColor)= 0;

	virtual IFXRESULT IFXAPI SetSpecularColor(U32 index, IFXVector4* pColor)= 0;

	virtual IFXRESULT IFXAPI GetTexCoord(U32 index, IFXVector4* pVector4) = 0;

	virtual IFXRESULT IFXAPI SetTexCoord(U32 index, const IFXVector4* pVector4)= 0;

	virtual IFXRESULT IFXAPI GetPointMaterial(U32 index, U32* pPointMaterial)= 0;

	virtual IFXRESULT IFXAPI SetPointMaterial(U32 index, U32 pointMaterialID)= 0;

	virtual IFXRESULT IFXAPI GetTexPoint(U32 layer, U32 index, U32* pTexturePoint) = 0;

	virtual IFXRESULT IFXAPI SetTexPoint(
								U32 layer, U32 index, const U32* pTexturePoint) = 0;

	virtual IFXVector4 IFXAPI CalcBoundSphere()=0;
};

#endif
