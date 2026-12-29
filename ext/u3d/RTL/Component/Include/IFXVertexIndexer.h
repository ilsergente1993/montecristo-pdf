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

#ifndef IFXVERTEXINDEXER_H
#define IFXVERTEXINDEXER_H

#include "IFXIterators.h"

class IFXVertexIndexer : public IFXVertexIter
{
public:

	void MoveToIndex(U32 index)
	{
		U32 i;
		for(i = 0; i <= IFX_MESH_TC0; i++)
			m_ppIndexedData[i] = m_ppData[i] + index * m_puStride[i];
	}

	IFXVector3	*GetPosition(void)
	{
		return (IFXVector3*)(m_ppIndexedData[IFX_MESH_POSITION]);
	}

	void	SetPosition(const float *data)
	{
		*((IFXVector3*)(m_ppIndexedData[IFX_MESH_POSITION]))
														=data;
	}

	IFXVector3	*GetNormal(void)
	{
		return (IFXVector3*)(m_ppIndexedData[IFX_MESH_NORMAL]);
	}

	void	SetNormal(const float *data)
	{
		*((IFXVector3*)(m_ppIndexedData[IFX_MESH_NORMAL])) = data;
	}

	IFXVector2	*GetTexCoord(void)
	{
		return (IFXVector2*)(m_ppIndexedData[IFX_MESH_TC0]);
	}

	void		SetTexCoord(const float *data)
	{
		*((IFXVector2*)(m_ppIndexedData[IFX_MESH_TC0])) = data;
	}

	void		SetVertexAndNormal(long index,const float vert[3],
													const float normal[3])
	{
		MoveToIndex(index);
		SetPosition(vert);
		SetNormal(normal);
	}

private:
	U8*	m_ppIndexedData[IFX_MESH_TC0+1];
};

#endif
