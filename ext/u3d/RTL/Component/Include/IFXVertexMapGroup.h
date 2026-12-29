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

#ifndef IFXVERTEXMAPGROUP_H
#define IFXVERTEXMAPGROUP_H

#include "IFXResult.h"
#include "IFXDataTypes.h"
#include "IFXVertexMap.h"

class IFXVertexMapGroup
{
	public:
						IFXVertexMapGroup();
						~IFXVertexMapGroup();

		IFXRESULT		AllocateGroup(U32 numMeshes);

		IFXVertexMap*	GetMap(U32 meshNumber);

		U32				GetNumMaps();

	private:
		IFXVertexMap*	m_pMapArray;
		U32				m_arraySize;
};

IFXINLINE IFXVertexMap* IFXVertexMapGroup::GetMap(U32 meshNumber)
{
	IFXASSERT(meshNumber < m_arraySize);
	return &m_pMapArray[meshNumber];
}

IFXINLINE U32 IFXVertexMapGroup::GetNumMaps()
{
	return m_arraySize;
}

#endif
