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

#ifndef IFXUNITALLOCATOR_DOT_H
#define IFXUNITALLOCATOR_DOT_H

#include "IFXDataTypes.h"
#include "IFXResult.h"

class IFXUnitAllocator
{
public:

	IFXUnitAllocator();
	~IFXUnitAllocator();

	IFXRESULT  Initialize(U32 unitSize, U32 numUnits, U32 numGrowUnits);
	void       Deallocate(U8* pPtr);
	U32        SizeList();
	U32        NumAllocatedUnits();
	U32		   NumFreeUnits();
	U8        *Allocate();

private:

	U8  *m_pHeap;
	U8	*m_pFree;
	U8	*m_pEnd;

	U32  m_unitSize;
	U32	 m_numUnits;
	U32	 m_numGrowUnits;
    U32  m_firstSegmentSize;
    U32  m_growSegmentSize;
	U32	 m_freeListSize;
	U32	 m_allocListSize;
    U32  m_uNumGrownSegments;

	IFXRESULT  ThreadMemory(U8 *pPtr);
    IFXRESULT  Destroy();
	U8        *Grow();
};

IFXINLINE U32 IFXUnitAllocator::SizeList()
{
	return (m_allocListSize + m_freeListSize);
}

IFXINLINE U32 IFXUnitAllocator::NumAllocatedUnits()
{
	return (m_allocListSize);
}

IFXINLINE U32 IFXUnitAllocator::NumFreeUnits()
{
	return (m_freeListSize);
}

IFXINLINE U8 *IFXUnitAllocator::Allocate()
{
	U8 *pPtr = m_pFree;

	if( m_freeListSize == 0 )
	{

		if( !(pPtr = Grow()) ) return NULL;
	}

	m_pFree = (U8 *) *((U8**) pPtr);

	m_freeListSize --;
	m_allocListSize ++;

	return pPtr;
}

IFXINLINE void IFXUnitAllocator::Deallocate(U8 *pPtr)
{
	if( m_freeListSize == 0 )
	{

		m_pFree = pPtr;
	}
	else
	{

		U8 *tmpPtr = m_pFree;

		*((U8**) pPtr) = (U8*)tmpPtr;
		m_pFree = pPtr;
	}

	m_freeListSize++;
	m_allocListSize--;
}

#endif
