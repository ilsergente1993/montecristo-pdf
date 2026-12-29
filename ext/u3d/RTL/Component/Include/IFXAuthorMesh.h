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

#ifndef IFXAuthorMesh_H__
#define IFXAuthorMesh_H__

#include "IFXAuthor.h"
#include "IFXEnums.h"
#include "IFXUnknown.h"
#include "IFXVector3.h"
#include "IFXVector4.h"

IFXDEFINE_GUID(IID_IFXAuthorMesh,
0x677D73FB, 0x6CC, 0x4BC7, 0xAC, 0x4C, 0x77, 0x11, 0x0E, 0xFD, 0xA9, 0xC7);

#define IFX_E_AUTHOR_MESH_LOCKED \
		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_AUTHORGEOM, 0x01)

#define IFX_E_AUTHOR_MESH_NOT_LOCKED \
		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_AUTHORGEOM, 0x02)

#define IFX_AUTHOR_INVALID_INDEX (U32)-1

struct IFXAuthorFace
{
	U32& VertexA();
	U32& VertexB();
	U32& VertexC();
	IFXAuthorFace& Set(U32, U32, U32);
	U32 corner[3];

	IFXAuthorFace()
	{
		Set(0,0,0);
	}
};

const U32 IFX_BAD_INDEX32 = 0xFFFFFFFF;

enum IFXMESH_FLAGS
{
	IFXMESH_UNDEFINED			= 0x00000000,
	IFXMESH_UNLOCKED			= 0x00000001,
	IFXMESH_LOCKED				= 0x00000002,
	IFXMESH_ALLOCATED			= 0x00000004,
	IFXMESH_WANTATTRIBUTEMAPS   = 0x00000010,
	IFXMESH_FORCEDWORD			= 0x7FFFFFFF
};

enum IFXAuthorMeshNormalGen
{
	IFXAuthorMeshNormalGen_None = 0,
	IFXAuthorMeshNormalGen_Flat = 1,
	IFXAuthorMeshNormalGen_Smooth = 2,
	IFXAuthorMeshNormalGen_SmoothByMaterial = 3,

	IFXAuthorGeomNormalGen_FORCEDWORD = 0
};

struct IFXAuthorMeshDesc
{
	IFXAuthorMeshDesc();
	U32 NumFaces;
	U32 NumPositions;
	U32 NumNormals;
	U32 NumDiffuseColors;
	U32 NumSpecularColors;
	U32 NumTexCoords;
	U32 NumMaterials;
	U32 NumBaseVertices;
};

IFXINLINE IFXAuthorMeshDesc::IFXAuthorMeshDesc()
{
	IFXInitStruct(this);
}

class IFXAuthorMesh;

class CIFXAuthorMeshLocker
{
public:

	CIFXAuthorMeshLocker(IFXAuthorMesh *pInAuthorMesh = NULL);

	virtual ~CIFXAuthorMeshLocker();

	IFXRESULT Lock(IFXAuthorMesh* pInAuthorMesh);

	IFXRESULT Unlock();

private:
	IFXAuthorMesh* m_pAM;
};

typedef IFXAuthorMeshDesc IFXAuthorMeshOffsets;

class IFXAuthorMesh : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Allocate(const IFXAuthorMeshDesc* pInMeshDesc) = 0;

	virtual IFXRESULT IFXAPI Reallocate(const IFXAuthorMeshDesc* pInMeshDesc)	= 0;

	virtual IFXRESULT IFXAPI Deallocate() = 0;

	virtual IFXRESULT IFXAPI Copy(IFXREFIID interfaceID, void** ppOutNewAuthorMesh)= 0;

	virtual IFXRESULT IFXAPI GenerateNormals(IFXAuthorMeshNormalGen in_NormalType)	= 0;

	virtual const IFXAuthorMeshDesc* IFXAPI GetMeshDesc() = 0;

	virtual IFXRESULT IFXAPI SetMeshDesc(const IFXAuthorMeshDesc* pInMeshDesc) = 0;

	virtual const IFXAuthorMeshDesc* IFXAPI GetMaxMeshDesc() = 0;

	virtual IFXRESULT IFXAPI GetNumAllocatedTexFaceLayers(U32* pOutLayers) = 0;

	virtual IFXRESULT IFXAPI Lock() = 0;

	virtual IFXRESULT IFXAPI GetMaterials(IFXAuthorMaterial** ppOutMaterials) = 0;

	virtual IFXRESULT IFXAPI GetPositionFaces(IFXAuthorFace** ppOutPositionFaces)=  0;

	virtual IFXRESULT IFXAPI GetNormalFaces(IFXAuthorFace** ppOutNormalFaces) = 0;

	virtual IFXRESULT IFXAPI GetDiffuseFaces(IFXAuthorFace** ppOutDiffuseFaces) = 0;

	virtual IFXRESULT IFXAPI GetSpecularFaces(IFXAuthorFace** ppOutSpecularFaces) = 0;

	virtual IFXRESULT IFXAPI GetTexFaces(U32 index, IFXAuthorFace** ppOutTexFaces) = 0;

	virtual IFXRESULT IFXAPI GetFaceMaterials(U32** ppOutFaceMaterials)= 0;

	virtual IFXRESULT IFXAPI GetBaseVertices(U32** ppOutBaseVertices)= 0;

	virtual IFXRESULT IFXAPI GetPositions(IFXVector3** ppOutPositions) = 0;

	virtual IFXRESULT IFXAPI GetNormals(IFXVector3** ppOutNormals) = 0;

	virtual IFXRESULT IFXAPI GetDiffuseColors(IFXVector4** ppOutDiffuseColors) = 0;

	virtual IFXRESULT IFXAPI GetSpecularColors(IFXVector4** ppOutSpecularColors) = 0;

	virtual IFXRESULT IFXAPI GetTexCoords(IFXVector4** ppOutTexCoords) = 0;

	virtual IFXRESULT IFXAPI Unlock() = 0;

	virtual IFXRESULT IFXAPI GetMaterial(U32 index,
							IFXAuthorMaterial* pOutMaterial)	= 0;

	virtual IFXRESULT IFXAPI SetMaterial(
									U32 index,
									const IFXAuthorMaterial* pInMaterial) = 0;

	virtual IFXRESULT IFXAPI GetPositionFace(
									U32 index,
									IFXAuthorFace* pOutPositionFace) = 0;

	virtual IFXRESULT IFXAPI SetPositionFace(
									U32 index,
									const IFXAuthorFace* pInPositionFace) = 0;

	virtual IFXRESULT IFXAPI GetNormalFace(
									U32 index,
									IFXAuthorFace* pOutNormalFace) = 0;

	virtual IFXRESULT IFXAPI SetNormalFace(
									U32 index,
									const IFXAuthorFace* pInNormalFace) = 0;

	virtual IFXRESULT IFXAPI GetDiffuseFace(
									U32 index,
									IFXAuthorFace* pOutDiffuseFace) = 0;

	virtual IFXRESULT IFXAPI SetDiffuseFace(
									U32 index,
									const IFXAuthorFace* pInDiffuseFace) = 0;

	virtual IFXRESULT IFXAPI GetSpecularFace(
									U32 index,
									IFXAuthorFace* pOutSpecularFace) = 0;

	virtual IFXRESULT IFXAPI SetSpecularFace(
									U32 index,
									const IFXAuthorFace* pInSpecularFace) = 0;

	virtual IFXRESULT IFXAPI GetTexFace(
								U32 layer, U32 index,
								IFXAuthorFace* pOutTextureFace) = 0;

	virtual IFXRESULT IFXAPI SetTexFace(
								U32 layer, U32 index,
								const IFXAuthorFace* pInTextureFace) = 0;

	virtual IFXRESULT IFXAPI GetFaceMaterial(U32 index, U32* pOutuFaceMaterial)= 0;

	virtual IFXRESULT IFXAPI SetFaceMaterial(U32 index, U32 faceMaterialID) = 0;

	virtual IFXRESULT IFXAPI GetBaseVertex(U32 index, U32* pOutBaseVertex)= 0;

	virtual IFXRESULT IFXAPI SetBaseVertex(U32 index, U32 baseVertex) = 0;

	virtual IFXRESULT IFXAPI GetPosition(U32 index, IFXVector3* pOutVector3) = 0;

	virtual IFXRESULT IFXAPI SetPosition(U32 index, const IFXVector3* pInVector3) = 0;

	virtual IFXRESULT IFXAPI GetNormal(U32 index, IFXVector3* pOutVector3) = 0;

	virtual IFXRESULT IFXAPI SetNormal(U32 index, const IFXVector3* pInVector3) = 0;

	virtual IFXRESULT IFXAPI GetDiffuseColor(U32 index, IFXVector4* pOutColor) = 0;

	virtual IFXRESULT IFXAPI SetDiffuseColor(U32 index, IFXVector4* pInColor) = 0;

	virtual IFXRESULT IFXAPI GetSpecularColor(U32 index, IFXVector4* pOutColor)= 0;

	virtual IFXRESULT IFXAPI SetSpecularColor(U32 index, IFXVector4* pInColor)= 0;

	virtual IFXRESULT IFXAPI GetTexCoord(U32 index, IFXVector4* pOutVector4) = 0;

	virtual IFXRESULT IFXAPI SetTexCoord(U32 index, const IFXVector4* pInVector4) = 0;

	virtual IFXVector4 IFXAPI CalcBoundSphere() = 0;
};

IFXINLINE U32& IFXAuthorFace::VertexA()
{
	return corner[0];
}

IFXINLINE U32& IFXAuthorFace::VertexB()
{
	return corner[1];
}

IFXINLINE U32& IFXAuthorFace::VertexC()
{
	return corner[2];
}

IFXINLINE IFXAuthorFace& IFXAuthorFace::Set(U32 in_a, U32 in_b, U32 in_c)
{
	corner[0] = in_a;
	corner[1] = in_b;
	corner[2] = in_c;
	return *this;
}

IFXINLINE CIFXAuthorMeshLocker::CIFXAuthorMeshLocker(IFXAuthorMesh* pInAM)
{
	m_pAM = NULL;
	Lock(pInAM);
}

IFXINLINE CIFXAuthorMeshLocker::~CIFXAuthorMeshLocker()
{
	Unlock();
}

IFXINLINE IFXRESULT CIFXAuthorMeshLocker::Lock(IFXAuthorMesh* pInAM)
{
	IFXRESULT ir = IFX_OK;
	Unlock();
	m_pAM = pInAM;
	if(m_pAM)
	{
		m_pAM->AddRef();
		ir = m_pAM->Lock();
		if(IFXFAILURE(ir))
		{
			m_pAM->Release();
			m_pAM = NULL;
		}
	}
	return ir;
}

IFXINLINE IFXRESULT CIFXAuthorMeshLocker::Unlock()
{
	IFXRESULT ir = IFX_OK;
	if(m_pAM)
	{
		ir = m_pAM->Unlock();
		m_pAM->Release();
		m_pAM = NULL;
	}
	return ir;
}

#endif
