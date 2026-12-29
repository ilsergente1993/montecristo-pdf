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

#ifndef IFXFastAllocator_h
#define IFXFastAllocator_h

#include "IFXDataTypes.h"
#include "IFXResult.h"
#include "IFXDebug.h"

class IFXFastAllocator
{
public:
	IFXFastAllocator();
	virtual ~IFXFastAllocator();

	IFXRESULT Initialize(U32 initialSize, U32 growSize);

	void FreeAll();

	U8* Allocate(U32 size);

private:
	U8* GrowThenAllocate(U32 size);

	U32 m_initialSize;
	U32 m_growSize;
	U8* m_pHeap;
	U8* m_pFree;
	U8* m_pEnd;
};

inline U8* IFXFastAllocator::Allocate(U32 size)
{
	IFXASSERT((size & 0x00000003) == 0x00000000);
	U8 *pPtr = m_pFree;
	m_pFree += size;
	if (m_pFree <= m_pEnd)
		return pPtr;
	else
		return GrowThenAllocate(size);
}

#endif
