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
// IFXNeighborMesh.h

#ifndef IFX_NEIGHBORMESH_H
#define IFX_NEIGHBORMESH_H

class IFXMeshGroup;

#include "IFXUnknown.h"
#include "IFXNeighborFace.h"
#include "IFXCornerIter.h"
#include "IFXFatCornerIter.h"
#include "IFXVertexMapGroup.h"

IFXDEFINE_GUID(IID_IFXNeighborMesh,
0xfd45358, 0x266e, 0x44c6, 0x92, 0xb2, 0x1e, 0x13, 0x74, 0xa8, 0x0, 0x6f);

class IFXNeighborMesh : virtual public IFXUnknown
{
public:

    virtual IFXRESULT IFXAPI Allocate(IFXMeshGroup& rMeshGroup)=0;

  virtual void IFXAPI Deallocate()=0;

  virtual BOOL IFXAPI IsAllocated();

  virtual BOOL IFXAPI IsValid();

  virtual IFXRESULT IFXAPI Build(IFXMeshGroup& rInMeshGroup, IFXVertexMapGroup* pInVertexMap=0)=0;

  virtual IFXRESULT IFXAPI MarkAttributeDiscontinuities(IFXMeshGroup& rMeshGroup)=0;

  virtual void IFXAPI SetValid(  BOOL state);

  virtual U32 IFXAPI GetNumMeshes();

    virtual IFXNeighborFace* IFXAPI GetNeighborFaceArray(  U32 meshIndex);

  virtual void IFXAPI GetCornerIter(    U32 meshIndex,
                      U32 faceIndex,
                      U32 cornerIndex,
                      IFXCornerIter& rCornerIter);

  virtual void IFXAPI GetFatCornerIter(   U32 textureLayer,
                        U32 meshIndex,
                        U32 faceIndex,
                        U32 cornerIndex,
                        IFXFatCornerIter& rCornerIter);

protected:
  IFXNeighborMesh() {}
  virtual ~IFXNeighborMesh() {}

  IFXMeshGroup* m_pMeshGroup;
  BOOL m_validState;
  U32 m_numMeshes;
  IFXNeighborFace** m_ppNeighborFaces;
};
typedef IFXSmartPtr<IFXNeighborMesh> IFXNeighborMeshPtr;

IFXINLINE BOOL IFXNeighborMesh::IsAllocated()
{
  return BOOL(NULL != m_pMeshGroup);
}

IFXINLINE BOOL IFXNeighborMesh::IsValid()
{
  return m_validState;
}

IFXINLINE void IFXNeighborMesh::SetValid(BOOL state)
{
  m_validState = state;
}

IFXINLINE U32 IFXNeighborMesh::GetNumMeshes()
{
  return m_numMeshes;
}

IFXINLINE IFXNeighborFace* IFXNeighborMesh::GetNeighborFaceArray(  U32 meshIndex)
{
  IFXASSERT(m_ppNeighborFaces);
  IFXASSERT(meshIndex < m_numMeshes);
  return m_ppNeighborFaces[meshIndex];
}

IFXINLINE void IFXNeighborMesh::GetCornerIter(  U32 meshIndex,
                        U32 faceIndex,
                        U32 cornerIndex,
                        IFXCornerIter& rCornerIter)
{
  IFXASSERT(meshIndex < m_numMeshes);
  IFXASSERT(cornerIndex < 3);
  rCornerIter.Initialize(this, meshIndex, faceIndex, cornerIndex);

}

IFXINLINE void IFXNeighborMesh::GetFatCornerIter(  U32 textureLayer,
                          U32 meshIndex,
                          U32 faceIndex,
                          U32 cornerIndex,
                          IFXFatCornerIter& rCornerIter)
{
  IFXASSERT(meshIndex < m_numMeshes);
  IFXASSERT(cornerIndex < 3);
  rCornerIter.Initialize(this, meshIndex, faceIndex, cornerIndex, m_pMeshGroup, textureLayer);
}

#endif
