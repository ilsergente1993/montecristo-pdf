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

#ifndef IFXFATCORNERITER_H
#define IFXFATCORNERITER_H

#include "IFXCornerIter.h"
#include "IFXIterators.h"

class IFXNeighborMesh;
class IFXMeshGroup;

class IFXFatCornerIter : public IFXCornerIter
{
public:
    IFXFatCornerIter();

    IFXFace* GetFace();

  U16 GetVertexIndex();

    IFXVector3* GetPosition();

    IFXVector3* GetNormal();

    IFXVector2* GetTexCoord();

    void MoveClockwise();

    void MoveCounterClockwise();

    BOOL JumpAcross();

  BOOL JumpAcross(IFXCornerFlags** ppFlags);

  void Clone(IFXFatCornerIter* pSrcIter);

private:
    friend class IFXNeighborMesh;

  void Initialize(IFXNeighborMesh* pNeighborMesh,
				  U32 mesh, U32 face, U32 corner,
				  IFXMeshGroup* pMeshGroup,
				  U32 textureLayer);

  void LoadMesh();

  IFXMeshGroup* m_pMeshGroup;
  U32 m_textureLayer;
  IFXFace* m_pCurrFace;
  U16 m_currVertexIndex;

  IFXFaceIter m_faceIter;
  IFXVector3Iter m_positionIter;

  BOOL m_hasNormal;
  IFXVector3Iter m_normalIter;

  BOOL m_hasTexCoord;
  IFXVector2Iter m_texCoordIter;
};

IFXINLINE IFXFatCornerIter::IFXFatCornerIter() :
  m_pMeshGroup(NULL), m_textureLayer(0),
  m_pCurrFace(NULL), m_currVertexIndex(0),
  m_hasNormal(FALSE), m_hasTexCoord(FALSE)
{}

IFXINLINE void IFXFatCornerIter::MoveClockwise()
{

  IFXASSERT(m_pMeshGroup);
  IFXCornerIter::MoveClockwise();

  m_currVertexIndex = m_pCurrFace->Vertex(GetCornerIndex());
}

IFXINLINE void IFXFatCornerIter::MoveCounterClockwise()
{

  IFXASSERT(m_pMeshGroup);
  IFXCornerIter::MoveCounterClockwise();

  m_currVertexIndex = m_pCurrFace->Vertex(GetCornerIndex());
}

IFXINLINE BOOL IFXFatCornerIter::JumpAcross()
{

  IFXASSERT(m_pMeshGroup);
  BOOL isNewMesh = IFXCornerIter::JumpAcross();

  if (isNewMesh)
  {
    LoadMesh();
  }

  m_pCurrFace = m_faceIter.Index(GetFaceIndex());

  m_currVertexIndex = m_pCurrFace->Vertex(GetCornerIndex());

  return isNewMesh;
}

IFXINLINE BOOL IFXFatCornerIter::JumpAcross(IFXCornerFlags** ppFlags)
{
  IFXASSERT(m_pMeshGroup);
  BOOL isNewMesh = IFXCornerIter::JumpAcross(ppFlags);

  if (isNewMesh)
  {
    LoadMesh();
  }

  m_pCurrFace = m_faceIter.Index(GetFaceIndex());

  m_currVertexIndex = m_pCurrFace->Vertex(GetCornerIndex());

  return isNewMesh;
}

IFXINLINE IFXFace* IFXFatCornerIter::GetFace()
{
  IFXASSERT(m_pMeshGroup);
  return m_pCurrFace;
}

IFXINLINE U16 IFXFatCornerIter::GetVertexIndex()
{
  IFXASSERT(m_pMeshGroup);
  return m_currVertexIndex;
}

IFXINLINE IFXVector3* IFXFatCornerIter::GetPosition()
{
  IFXASSERT(m_pMeshGroup);
  return m_positionIter.Index(m_currVertexIndex);
}

IFXINLINE IFXVector3* IFXFatCornerIter::GetNormal()
{
  IFXASSERT(m_pMeshGroup);
  if (m_hasNormal)
    return m_normalIter.Index(m_currVertexIndex);
  else
    return NULL;

}

IFXINLINE IFXVector2* IFXFatCornerIter::GetTexCoord()
{
  IFXASSERT(m_pMeshGroup);
  if (m_hasTexCoord)
    return m_texCoordIter.Index(m_currVertexIndex);
  else
    return NULL;
}

IFXINLINE void IFXFatCornerIter::Clone(IFXFatCornerIter* pSrcIter)
{
  *this = *pSrcIter;
}

#endif
