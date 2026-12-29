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

#ifndef IFXVERTEXMAP_H
#define IFXVERTEXMAP_H

#include "IFXResult.h"
#include "IFXDebug.h"
#include "IFXDataTypes.h"

class IFXVertexMap
{
	public:
		IFXVertexMap();
		~IFXVertexMap();

		U32 GetNumMapEntries(void);

		U32 GetNumVertexCopies(U32 originalVertexIndex);

		IFXRESULT GetVertexCopy(U32 originalVertexIndex,
								U32 copyIndex,
								U32* pIndexIFXMesh,
								U32* pIndexIFXVertex);

		IFXRESULT Concatenate(U32* pMapArray, U32 arraySize);

		IFXRESULT ConcatenateVertexMap(IFXVertexMap* pVMap,
									   IFXVertexMap** ppResultMap);

		IFXRESULT AllocateMap(U32 numOrigVertices);

		IFXRESULT AddVertex(U32 origVertexIndex, U32 indexIFXMesh,
							U32 indexIFXVertex);

	private:

		U32 m_mapSize;

		struct MeshVert {
			U32 mesh;
			U32 vert;
		};

		U32*		m_pCounts;
		U32*		m_pBlockSizes;
		MeshVert**	m_ppCopies;
};

IFXINLINE U32 IFXVertexMap::GetNumVertexCopies(U32 meshVertexIndex)
{
	U32 result = 0;

	IFXASSERT(meshVertexIndex < m_mapSize);

	if (meshVertexIndex < m_mapSize)
	{
		result = m_pCounts[meshVertexIndex];
	}

	return result;
}

IFXINLINE IFXRESULT IFXVertexMap::GetVertexCopy(U32  meshVertexIndex,
												U32  copyIndex,
												U32* pIndexIFXMesh,
												U32* pIndexIFXVertex)
{
	IFXRESULT result = IFX_OK;

	IFXASSERT(pIndexIFXMesh);
	IFXASSERT(pIndexIFXVertex);

	if ( (NULL != pIndexIFXMesh) && (NULL != pIndexIFXVertex) )
	{
		IFXASSERT(meshVertexIndex < m_mapSize);
		IFXASSERT(copyIndex < m_pCounts[meshVertexIndex]);

		if ( (meshVertexIndex < m_mapSize) && (copyIndex < m_pCounts[meshVertexIndex]) )
		{
			MeshVert& mapEntry = m_ppCopies[meshVertexIndex][copyIndex];
			*pIndexIFXMesh   = mapEntry.mesh;
			*pIndexIFXVertex = mapEntry.vert;
		}
		else
		{
			result = IFX_E_INVALID_RANGE;
		}
	}
	else
	{
		result = IFX_E_INVALID_POINTER;
	}

	return result;
}

#endif
