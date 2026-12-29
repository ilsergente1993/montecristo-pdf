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

#ifndef IFX_MESH_H
#define IFX_MESH_H

#include "IFXMeshGroup.h"
#include "IFXNeighborFace.h"
#include "IFXVertexAttributes.h"
#include "IFXFace.h"
#include "IFXInterleavedData.h"
#include "IFXUnknown.h"
#include "IFXEnums.h"

class IFXUVMapParameters;
class IFXMatrix4x4;

IFXDEFINE_GUID(IID_IFXMesh,
0x177de3bf, 0xf9aa, 0x46ad, 0xa0, 0xac, 0x88, 0x15, 0x28, 0x70, 0x8b, 0xe0);

enum EIFXRenderable
{
	IFXRENDERABLE_ELEMENT_TYPE_MESH,
	IFXRENDERABLE_ELEMENT_TYPE_LINESET,
	IFXRENDERABLE_ELEMENT_TYPE_POINTSET,
	IFXRENDERABLE_ELEMENT_TYPE_GLYPH
};

class IFXMesh : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Allocate(	IFXVertexAttributes vaAttribs,
										U32 uNumVertices,
										U32 uNumFaces )=0;

	virtual IFXRESULT IFXAPI Copy( IFXMesh& rSrcMesh )=0;

	virtual IFXRESULT IFXAPI FastCopy(	IFXMesh& rSrcMesh,
										U32 uStartVertex,
										U32 uNumVertices,
										U32 uStartFace,
										U32 uNumFaces )=0;

	virtual IFXRESULT IFXAPI TransferData(IFXMesh& rSrcMesh,
										IFXMeshAttributes uTransferAttr,
										IFXMeshAttributes uCopyAttr )=0;

	virtual IFXRESULT IFXAPI IncreaseSize(U32 uNumNewFaces, U32 uNumNewVerts)=0;

	virtual IFXRESULT IFXAPI GetVertexIter(IFXVertexIter& iter)=0;

	IFXRESULT IFXAPI GetPositionIter(IFXVector3Iter& iter);

	IFXRESULT IFXAPI GetNormalIter(IFXVector3Iter& iter);

	IFXRESULT IFXAPI GetTexCoordIter(IFXIterator& iter, U32 uLayer=0);

	virtual IFXRESULT IFXAPI GetVectorIter(IFXenum eType, IFXIterator& iter)=0;

	virtual IFXRESULT IFXAPI GetFaceIter(IFXFaceIter& iter)=0;

	virtual IFXRESULT IFXAPI GetU16FaceIter(IFXU16FaceIter& iter)=0;

	virtual IFXRESULT IFXAPI GetU32FaceIter(IFXU32FaceIter& iter)=0;

	virtual IFXRESULT IFXAPI GetLineIter(IFXLineIter& iter)=0;

	virtual IFXRESULT IFXAPI GetU16LineIter(IFXU16LineIter& iter)=0;

	virtual IFXRESULT IFXAPI GetU32LineIter(IFXU32LineIter& iter)=0;

	virtual IFXRESULT IFXAPI GetMeshData(IFXenum eMeshAttribute, IFXInterleavedData*& pMeshData)=0;

	virtual IFXRESULT IFXAPI SetMeshData(IFXenum eMeshAttribute, IFXInterleavedData* pMeshData)=0;

	virtual IFXRESULT IFXAPI GetInterleavedVertexData(IFXInterleavedData*& pMeshData)=0;

	virtual IFXRESULT IFXAPI PurgeRenderData()=0;

	virtual IFXRESULT IFXAPI GetVersionWord(IFXenum eMeshAttribute,
											U32& uVersionWord)=0;

	virtual IFXRESULT IFXAPI UpdateVersionWord(IFXenum eMeshAttribute)=0;

	virtual IFXVertexAttributes IFXAPI GetAttributes()=0;

	virtual U32 IFXAPI GetNumAllocatedVertices()=0;

	virtual U32 IFXAPI GetMaxNumVertices()=0;

	virtual U32 IFXAPI GetNumVertices()=0;

	virtual U32 IFXAPI GetNumAllocatedFaces()=0;

	virtual U32 IFXAPI GetMaxNumFaces()=0;

	virtual U32 IFXAPI GetNumFaces()=0;

	virtual IFXRESULT	IFXAPI AllocateLines(U32 uNumLines) = 0;

	virtual U32 IFXAPI GetNumAllocatedLines()=0;

	virtual U32 IFXAPI GetMaxNumLines()=0;

	virtual U32 IFXAPI GetNumLines()=0;

	virtual IFXRESULT IFXAPI SetMaxNumVertices(U32 uNumVertices)=0;

	virtual IFXRESULT IFXAPI SetMaxNumFaces(U32 uNumFaces)=0;

	virtual IFXRESULT IFXAPI SetMaxNumLines(U32 uNumLines)=0;

	virtual IFXRESULT IFXAPI SetNumVertices(U32 uNumVertices)=0;

	virtual IFXRESULT IFXAPI SetNumFaces(U32 uNumFaces)=0;

	virtual IFXRESULT IFXAPI SetNumLines(U32 uNumLines)=0;

	virtual IFXRESULT IFXAPI GetBoundingSphere(IFXVector4& vBoundSphere)=0;

	virtual IFXRESULT IFXAPI SetBoundingSphere(const IFXVector4& vBoundSphere)=0;

	virtual IFXRESULT IFXAPI CalcBoundingSphere()=0;

	virtual BOOL IFXAPI IsColorBGR(U32 uColorNum=0)=0;

	virtual IFXRESULT IFXAPI SwizzleDiffuseColors()=0;

	virtual IFXRESULT IFXAPI SwizzleSpecularColors()=0;

	virtual U32 IFXAPI GetId() const =0;

	virtual U32 IFXAPI NewId() = 0;

	virtual void IFXAPI SetId( U32 id ) = 0;

	virtual IFXRESULT IFXAPI SetRenderTexCoordsInUse(IFXMeshAttributes eTexCoordBits)=0;

	virtual IFXMeshAttributes IFXAPI GetRenderTexCoordsInUse()=0;

	virtual IFXRESULT IFXAPI SetNumTextureCoords(U32 uNumTextureCoords)=0;

	virtual U32 IFXAPI GetNumTextureCoords() const=0;

	virtual IFXUVMapParameters& IFXAPI GetUVMapParameters(U32 uTexLayer)=0;

	virtual IFXRESULT IFXAPI ReverseNormals()=0;

	virtual IFXRESULT IFXAPI  GetOffsetTransform( IFXMatrix4x4* pMatrix )const=0;

	virtual IFXRESULT IFXAPI  SetOffsetTransform( IFXMatrix4x4* pMatrix )=0;

protected:
	IFXMesh() {}
	virtual ~IFXMesh() {}

public:

	virtual EIFXRenderable IFXAPI GetRenderableType() const =0;

	virtual void IFXAPI SetRenderableType( EIFXRenderable type ) = 0;
};
typedef IFXSmartPtr<IFXMesh> IFXMeshPtr;

IFXINLINE IFXRESULT IFXMesh::GetPositionIter(IFXVector3Iter& iter)
{
	return GetVectorIter(IFX_MESH_POSITION, iter);
}

IFXINLINE IFXRESULT IFXMesh::GetNormalIter(IFXVector3Iter& iter)
{
	return GetVectorIter(IFX_MESH_NORMAL, iter);
}

IFXINLINE IFXRESULT IFXMesh::GetTexCoordIter(IFXIterator& iter, U32 uLayer)
{
	return GetVectorIter(IFXenum(IFX_MESH_TC0 + uLayer), iter);
}

#endif
