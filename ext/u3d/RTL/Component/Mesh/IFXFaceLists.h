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
//
//	IFXFaceLists.h
//
//	DESCRIPTION
//		For every edge, this object stores a list of faces that share
//		the edge.
//
//	NOTES
//
//***************************************************************************

#ifndef IFXFaceLists_h
#define IFXFaceLists_h

#include "IFXFastAllocator.h"

#define IFX_CORNER_INDEX_MASK			0x00000003
#define IFX_EDGE_ORDER_FLIPPED_MASK		0x00000004

struct IFXFaceListsFaceNode
{
	U32 meshIndex;
	U32 faceIndex;
	U32 cornerInfo;
	IFXFaceListsFaceNode* next;
};

struct IFXFaceListsEdgeNode
{
	U32 vertexID;
	IFXFaceListsFaceNode* first;
	IFXFaceListsEdgeNode* next;
};

class IFXFaceLists
{
public:
	IFXFaceLists();
	~IFXFaceLists();

	IFXRESULT Initialize(U32 numVertices);

	IFXRESULT AddFace(U32 meshIndex, U32 faceIndex, U32 cornerIndex, U32 v1, U32 v2);

	BOOL FirstEdge();

	BOOL NextEdge();

	void GetFace(U32* pMeshIndex, U32* pFaceIndex, U32* pCornerInfo);

	BOOL NextFace();

private:
	IFXFastAllocator m_allocator;
	U32 m_numVertices;
	IFXFaceListsEdgeNode** m_pEdgeTable;

	U32 m_currV1;
	IFXFaceListsEdgeNode** m_pCurrEdgeList;
	IFXFaceListsEdgeNode** m_pEndEdgeList;
	IFXFaceListsEdgeNode* m_pCurrEdge;
	IFXFaceListsFaceNode* m_pCurrFace;
};

inline void IFXFaceLists::GetFace(U32* pMeshIndex, U32* pFaceIndex, U32* pCornerInfo)
{
	*pMeshIndex = m_pCurrFace->meshIndex;
	*pFaceIndex = m_pCurrFace->faceIndex;
	*pCornerInfo = m_pCurrFace->cornerInfo;

}

inline BOOL IFXFaceLists::NextFace()
{
	m_pCurrFace = m_pCurrFace->next;
	return BOOL(NULL != m_pCurrFace);
}

#endif
