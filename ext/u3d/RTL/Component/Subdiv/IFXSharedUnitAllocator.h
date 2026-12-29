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
//	IFXSharedUnitAllocator.h
//
//	DESCRIPTION
//		This module defines the IFXSharedUnitAllocator class.  It provides
//	an "fast" alternative to the standard NEW and DELETE operators provided
//	by C++.  The allocator doles out "unitSize" chunks of memory, manages a
//	freelist, grows by "growSize" when the current memory has been exhausted,
//	and provides a per object reference counter.
//
//	NOTES
//
//***************************************************************************

#ifndef IFXSHAREDUNITALLOCATOR_DOT_H
#define IFXSHAREDUNITALLOCATOR_DOT_H

#include <memory.h>
#include "IFXResult.h"
#include "IFXDataTypes.h"
#include "IFXDebug.h"

#define  ALREADYDEALLOCATED   0xffffffff;

class IFXSharedUnitAllocator
{

public:

	IFXSharedUnitAllocator();
	~IFXSharedUnitAllocator();

	IFXRESULT  Initialize(U32 unitSize, U32 numUnits, U32 numGrowUnits);

	U8      *Allocate();
	void    Deallocate(U8* pPtr);
	U32     IncRefCount(U8 *pPtr);
	U32     SizeList();
	U32		NumAllocatedUnits();
	U32		NumFreeUnits();

private:

	U8  *m_pHeap;
	U8	*m_pFree;
	U8	*m_pEnd;

	U32  m_unitSize;
	U32	 m_numUnits;
	U32	 m_numGrowUnits;
	U32	 m_refCountOffset;
    U32  m_firstSegmentSize;
    U32  m_growSegmentSize;
	U32	 m_freeListSize;
	U32	 m_allocListSize;
    U32  m_uNumGrownSegments;

	IFXRESULT  ThreadMemory(U8 *pPtr);
    IFXRESULT  Destroy();
	U32        DecRefCount(U8 *pPtr);
	U8        *Grow();
};

IFXINLINE U32 IFXSharedUnitAllocator::SizeList()
{
	return (m_allocListSize + m_freeListSize);
}

IFXINLINE U32 IFXSharedUnitAllocator::NumAllocatedUnits()
{
	return (m_allocListSize);
}

IFXINLINE U32 IFXSharedUnitAllocator::NumFreeUnits()
{
	return (m_freeListSize);
}

IFXINLINE U32 IFXSharedUnitAllocator::IncRefCount(U8* pPtr)
{

	pPtr += m_refCountOffset;

	U32 uRefCount = *pPtr;

	uRefCount++;

	*pPtr = uRefCount;

   return uRefCount;
}

IFXINLINE U32 IFXSharedUnitAllocator::DecRefCount(U8* pPtr)
{

	pPtr += m_refCountOffset;

	U32 uRefCount = *pPtr;

	if( uRefCount == 0 )
		return ALREADYDEALLOCATED;

	IFXASSERT (m_allocListSize);

	uRefCount--;

	*pPtr = uRefCount;

	return uRefCount;
}

IFXINLINE U8 *IFXSharedUnitAllocator::Allocate()
{
	U8 *pPtr = m_pFree;

	if( m_freeListSize == 0 )
	{

		if( !(pPtr = Grow()) ) return NULL;
	}

	m_pFree = (U8 *) *((U8**) pPtr);

	m_freeListSize --;
	m_allocListSize ++;

	IncRefCount(pPtr);

	return pPtr;
}

IFXINLINE void IFXSharedUnitAllocator::Deallocate(U8 *pPtr)
{

	U32 refCount = DecRefCount(pPtr);

	if( refCount == 0 )
	{

		IFXASSERT (m_allocListSize);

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

#ifdef _DEBUG
		U32 uPreviousAllocListSize = m_allocListSize;
#endif
		m_allocListSize --;
		m_freeListSize ++;

		IFXASSERT(m_allocListSize < uPreviousAllocListSize);
	}
}

#endif
