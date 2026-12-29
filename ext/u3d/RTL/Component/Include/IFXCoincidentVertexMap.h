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

#ifndef IFXCOINCEDENTVERTEXMAP_H
#define IFXCOINCEDENTVERTEXMAP_H

#include "IFXVertexMapGroup.h"

class IFXCoincidentVertexMap
{
public:
	IFXCoincidentVertexMap();
	~IFXCoincidentVertexMap();

	IFXRESULT Initialize(IFXMeshGroup* pMeshGroup);

	IFXRESULT Initialize(IFXMeshGroup* pMeshGroup,
						 IFXVertexMapGroup* pVertexMapGroup);

	U32 GetNumVertexID();

	U32 Convert(U32 meshIndex, U32 vertexIndex);

private:

	U32		m_numMeshes;

	U32**	m_ppCoincidentVertexID;

	U32		m_numVertexID;
};

IFXINLINE U32 IFXCoincidentVertexMap::GetNumVertexID()
{
	return m_numVertexID;
}

IFXINLINE U32 IFXCoincidentVertexMap::Convert(U32 meshIndex, U32 vertexIndex)
{
	return m_ppCoincidentVertexID[meshIndex][vertexIndex];
}

#endif
