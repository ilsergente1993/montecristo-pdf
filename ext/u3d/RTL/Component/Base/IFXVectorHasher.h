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

#ifndef IFXVECTORHASHER_H
#define IFXVECTORHASHER_H

#include "IFXVector3.h"

struct IFXVectorHasherVectorNode
{
	U32 meshIndex;
	U32 index;
	IFXVectorHasherVectorNode* pNext;
};

struct IFXVectorHasherBinNode
{
	IFXVector3* pVector;
	IFXVectorHasherVectorNode* pFront;
	IFXVectorHasherBinNode* pNext;
};

class IFXVectorHasherNodeIterator
{
public:
	IFXVectorHasherNodeIterator();
	~IFXVectorHasherNodeIterator();

	void Initialize(IFXVectorHasherVectorNode* pNode);

	void Get(U32* pMeshIndex, U32* pIndex);

	BOOL Next();

private:
	IFXVectorHasherVectorNode* m_pCurrNode;
};

class IFXVectorHasherBinIterator
{
public:
	IFXVectorHasherBinIterator();
	~IFXVectorHasherBinIterator();

	void Initialize(IFXVectorHasherBinNode** ppCurrBinList,
					IFXVectorHasherBinNode** ppEndBinList);

	void GetNodeIterator(IFXVectorHasherNodeIterator* pIter);

	BOOL Next();

private:
	IFXVectorHasherBinNode** m_ppCurrBinList;
	IFXVectorHasherBinNode** m_ppEndBinList;
	IFXVectorHasherBinNode*	 m_pCurrBin;
};

class IFXVectorHasher
{
public:
	IFXVectorHasher();
	~IFXVectorHasher();

	IFXRESULT Initialize(U32 numVectors,
						 IFXVector3* pMin,
						 IFXVector3* pMax);

	IFXRESULT AddVector(IFXVector3* pVector, U32 meshIndex, U32 vertexIndex);

	BOOL GetBinIterator(IFXVectorHasherBinIterator* pIter);

private:

	IFXVectorHasherBinNode** GetBinList(IFXVector3* pVector);

	IFXVectorHasherBinNode* GetBinNode(IFXVectorHasherBinNode** ppFront,
									   IFXVector3* pVector);

	IFXRESULT AddVectorNode(IFXVectorHasherVectorNode** ppFront,
		                    U32 meshIndex, U32 index);

	U32 m_dim;
	U32 m_dimSquared;
	U32 m_dimCubed;
	IFXVector3 m_origin;
	IFXVector3 m_scale;
	IFXVectorHasherBinNode** m_ppBins;
};

IFXINLINE IFXVectorHasherNodeIterator::IFXVectorHasherNodeIterator()
{
	m_pCurrNode = NULL;
}

IFXINLINE IFXVectorHasherNodeIterator::~IFXVectorHasherNodeIterator()
{

}

IFXINLINE void IFXVectorHasherNodeIterator::Initialize(
											IFXVectorHasherVectorNode* pNode)
{
	m_pCurrNode = pNode;
}

IFXINLINE void IFXVectorHasherNodeIterator::Get(U32* pMeshIndex, U32* pIndex)
{
	IFXASSERT(m_pCurrNode);
	IFXASSERT(pMeshIndex);
	IFXASSERT(pIndex);

	if ( (NULL != pMeshIndex) && (NULL != pIndex) && (NULL != m_pCurrNode) )
	{
		*pMeshIndex = m_pCurrNode->meshIndex;
		*pIndex = m_pCurrNode->index;
	}
	else
	{
		if (NULL != pMeshIndex) *pMeshIndex = 0;
		if (NULL != pIndex) *pIndex = 0;
	}
}

IFXINLINE BOOL IFXVectorHasherNodeIterator::Next()
{
	m_pCurrNode = m_pCurrNode->pNext;
	return BOOL(NULL != m_pCurrNode);
}

IFXINLINE IFXVectorHasherBinIterator::IFXVectorHasherBinIterator()
{
	m_ppCurrBinList = NULL;
	m_ppEndBinList = NULL;
	m_pCurrBin = NULL;
}

IFXINLINE IFXVectorHasherBinIterator::~IFXVectorHasherBinIterator()
{

}

IFXINLINE void IFXVectorHasherBinIterator::Initialize(
										IFXVectorHasherBinNode** ppCurrBinList,
										IFXVectorHasherBinNode** ppEndBinList)
{
	IFXASSERT(ppCurrBinList);
	IFXASSERT(ppEndBinList);

	if ( (NULL != ppCurrBinList) && (NULL != ppEndBinList) )
	{
		IFXASSERT(*ppCurrBinList);

		if (NULL != *ppCurrBinList)
		{
			m_ppCurrBinList = ppCurrBinList;
			m_ppEndBinList = ppEndBinList;
			m_pCurrBin = *ppCurrBinList;
		}
	}
}

IFXINLINE void IFXVectorHasherBinIterator::GetNodeIterator(
											IFXVectorHasherNodeIterator* pIter)
{
	IFXASSERT(pIter);

	if (NULL != pIter)
	{
		pIter->Initialize(m_pCurrBin->pFront);
	}
}

IFXINLINE BOOL IFXVectorHasherBinIterator::Next()
{
	m_pCurrBin = m_pCurrBin->pNext;

	if (NULL == m_pCurrBin)
	{
		while(++m_ppCurrBinList < m_ppEndBinList  &&  *m_ppCurrBinList == NULL)
		{
		}

		if (m_ppCurrBinList < m_ppEndBinList)
			m_pCurrBin = *m_ppCurrBinList;
	}

	return BOOL(NULL != m_pCurrBin);
}

#endif
