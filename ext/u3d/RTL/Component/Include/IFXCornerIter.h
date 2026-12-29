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

#ifndef IFXCORNERITER_H
#define IFXCORNERITER_H

#include "IFXDataTypes.h"
#include "IFXNeighborFace.h"

class IFXNeighborMesh;
class IFXFatCornerIter;

const U32 g_ClockWise[] = {1, 2, 0};
const U32 g_CounterClockWise[] = {2, 0, 1};

IFXINLINE U32 Clockwise(const U32 corner)
{
	IFXASSERT(corner < 3);
	return g_ClockWise[corner];
}

IFXINLINE U32 CounterClockwise(const U32 corner)
{
	IFXASSERT(corner < 3);
	return g_CounterClockWise[corner];
}

class IFXCornerIter
{
public:
    IFXCornerIter();

    U32 GetMeshIndex();
    U32 GetFaceIndex();
    U32 GetCornerIndex();

	IFXNeighborFace* GetCurrentFace();

	IFXCornerFlags* GetCornerFlags();

	IFXFaceFlags* GetFaceFlags();

    void MoveClockwise();

    void MoveCounterClockwise();

	BOOL JumpAcross();

	BOOL JumpAcross(IFXCornerFlags** ppFlags);

	BOOL IsEqualFace(IFXCornerIter* pIter);

	BOOL IsNotEqualFace(IFXCornerIter* pIter);

	BOOL IsEqualCorner(IFXCornerIter* pIter);

	BOOL IsNotEqualCorner(IFXCornerIter* pIter);

    void Clone(IFXCornerIter* pSrcIter);

	void MoveLink(IFXCornerIter* pDstIter);

private:
    friend class IFXNeighborMesh;
    friend class IFXFatCornerIter;

    void Initialize(IFXNeighborMesh* pNeighborMesh,
					U32 mesh, U32 face, U32 corner);

	void LoadMesh();

	U32 m_mesh;
	U32 m_face;
	U32 m_corner;

	IFXNeighborMesh* m_pNeighborMesh;

	IFXNeighborFace* m_pNeighborFaces;
};

IFXINLINE IFXCornerIter::IFXCornerIter() :
	m_mesh(0), m_face(0), m_corner(0),
	m_pNeighborMesh(NULL), m_pNeighborFaces(NULL)
{
}

IFXINLINE U32 IFXCornerIter::GetMeshIndex()
{
	return m_mesh;
}

IFXINLINE U32 IFXCornerIter::GetFaceIndex()
{
	return m_face;
}

IFXINLINE U32 IFXCornerIter::GetCornerIndex()
{
	return m_corner;
}

IFXINLINE IFXNeighborFace* IFXCornerIter::GetCurrentFace()
{
	return &m_pNeighborFaces[m_face];
}

IFXINLINE IFXCornerFlags* IFXCornerIter::GetCornerFlags()
{
	return m_pNeighborFaces[m_face].GetCornerFlags(m_corner);
}

IFXINLINE IFXFaceFlags* IFXCornerIter::GetFaceFlags()
{
	return m_pNeighborFaces[m_face].GetFaceFlags();
}

IFXINLINE void IFXCornerIter::MoveClockwise()
{
	m_corner = Clockwise(m_corner);
}

IFXINLINE void IFXCornerIter::MoveCounterClockwise()
{
	m_corner = CounterClockwise(m_corner);
}

IFXINLINE BOOL IFXCornerIter::JumpAcross()
{
	BOOL result = IFX_TRUE;

	U32 newMesh;
	IFXCornerFlags* pFlags;

	m_pNeighborFaces[m_face].GetNeighbor(m_corner, &newMesh, &m_face, &pFlags);
	m_corner = pFlags->cornerIndex;

	if (newMesh != m_mesh)
	{
		m_mesh = newMesh;
		LoadMesh();
	}
	else
	{
		result = IFX_FALSE;
	}

	return result;
}

IFXINLINE BOOL IFXCornerIter::JumpAcross(IFXCornerFlags** ppFlags)
{
	U32 newMesh;
	m_pNeighborFaces[m_face].GetNeighbor(m_corner, &newMesh, &m_face, ppFlags);
	m_corner = (*ppFlags)->cornerIndex;
	if (newMesh != m_mesh)
	{
		m_mesh = newMesh;
		LoadMesh();
		return TRUE;
	}
	return FALSE;
}

IFXINLINE BOOL IFXCornerIter::IsEqualFace(IFXCornerIter* pIter)
{
	return ( (m_mesh == pIter->GetMeshIndex()) &&
		     (m_face == pIter->GetFaceIndex()) );
}

IFXINLINE BOOL IFXCornerIter::IsNotEqualFace(IFXCornerIter* pIter)
{
	return ( (m_mesh != pIter->GetMeshIndex()) ||
		     (m_face != pIter->GetFaceIndex()) );
}

IFXINLINE BOOL IFXCornerIter::IsEqualCorner(IFXCornerIter* pIter)
{
	return ( (m_mesh == pIter->GetMeshIndex()) &&
			 (m_face == pIter->GetFaceIndex()) &&
			 (m_corner == pIter->GetCornerIndex()) );
}

IFXINLINE BOOL IFXCornerIter::IsNotEqualCorner(IFXCornerIter* pIter)
{
	return ( (m_mesh != pIter->GetMeshIndex()) ||
			 (m_face != pIter->GetFaceIndex()) ||
			 (m_corner != pIter->GetCornerIndex()) );
}

IFXINLINE void IFXCornerIter::Clone(IFXCornerIter* pSrcIter)
{
	*this = *pSrcIter;
}

IFXINLINE void IFXCornerIter::MoveLink(IFXCornerIter* pDstIter)
{
	IFXNeighborFace* pSrcFace = &m_pNeighborFaces[m_face];

	pSrcFace->SetNeighbor(m_corner,
						  pDstIter->GetMeshIndex(),
						  pDstIter->GetFaceIndex(),
						  pDstIter->GetCornerIndex());
}

#endif
