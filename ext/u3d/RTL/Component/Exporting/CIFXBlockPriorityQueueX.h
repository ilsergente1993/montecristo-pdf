//***************************************************************************
//
//  Copyright (c) 2002 - 2006 Intel Corporation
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
// CIFXBlockPriorityQueueX.h
//
// DESCRIPTION:
//     Declaration of CIFXBlockPriorityQueueX class which implements
// the IFXBlockPriorityQueueX and IFXBlockPriorityQueue interfaces.
// IFXBlockPriorityQueue is used to hold a list of pointers to IFXDataBlock.
//
//*****************************************************************************
#ifndef __CIFXBLOCKPRIORITYQUEUEX_H__
#define __CIFXBLOCKPRIORITYQUEUEX_H__

#include "IFXDataBlockQueueX.h"
#include "IFXAutoRelease.h"

struct IFXDataBlockNodeX
{

	IFXDataBlockNodeX();

	~IFXDataBlockNodeX();

	BOOL m_isPriorityNode;
	U32 m_priority;

	union
	{
		IFXDataBlockX*		m_pDataBlock;
		IFXDataBlockNodeX*	m_pLast;
	};

	union
	{
		IFXDataBlockNodeX*	m_pLastPriority;
		IFXDataBlockNodeX*	m_pNextPriority;
	};

	IFXDataBlockNodeX* m_pNext;
};

class CIFXBlockPriorityQueueX : public IFXDataBlockQueueX
{
public:

	virtual void IFXAPI  ClearX();

	virtual void IFXAPI  GetNextBlockX(IFXDataBlockX*& rpDataBlock, BOOL& rbDone);

	virtual void IFXAPI  PeekNextBlockX(IFXDataBlockX*& rpDataBlockX);

	virtual void IFXAPI  AppendBlockX(IFXDataBlockX& rDataBlock);

	virtual void IFXAPI  CopyX(IFXDataBlockQueueX*& rpDataBlockQueue);

	virtual U32 IFXAPI  AddRef( void );
	virtual U32 IFXAPI  Release( void );
	virtual IFXRESULT IFXAPI  QueryInterface( IFXREFIID	interfaceId, void** ppInterface);

	friend IFXRESULT IFXAPI_CALLTYPE CIFXBlockPriorityQueueX_Factory( IFXREFIID interfaceId,
													  void** ppInterface );
private:

	CIFXBlockPriorityQueueX();
	virtual ~CIFXBlockPriorityQueueX();

	U32 m_uRefCount;

	IFXDataBlockNodeX* m_pQueue;

	BOOL m_accessing;
};

#endif
