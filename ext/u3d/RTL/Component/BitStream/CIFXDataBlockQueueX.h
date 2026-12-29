//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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
// CIFXDataBlockQueueX.h
//
// DESCRIPTION:
//     Declaration of CIFXDataBlockQueue class which implements
// the IFXDataBlockQueue interface.  IFXDataBlockQueue is used
// to hold a list of pointers to IFXDataBlock.
//
//*****************************************************************************
#ifndef CIFXDATABLOCKQUEUEX_H__
#define CIFXDATABLOCKQUEUEX_H__

#include "IFXDataBlockQueueX.h"
#include "IFXAutoRelease.h"

class CIFXDataBlockQueueX : public IFXDataBlockQueueX
{
public:

	virtual void IFXAPI  ClearX();

	virtual void IFXAPI  GetNextBlockX(IFXDataBlockX*& rpDataBlockX, BOOL& rbDone);

	virtual void IFXAPI  PeekNextBlockX(IFXDataBlockX*& rpDataBlockX);

	virtual void IFXAPI  AppendBlockX(IFXDataBlockX& rDataBlockX);

	virtual void IFXAPI  CopyX(IFXDataBlockQueueX*& rpDataBlockQueueX);

	virtual U32 IFXAPI  AddRef( void );
	virtual U32 IFXAPI  Release( void );
	virtual IFXRESULT IFXAPI  QueryInterface( IFXREFIID	interfaceId, void** ppInterface);

	friend IFXRESULT IFXAPI_CALLTYPE CIFXDataBlockQueueX_Factory(IFXREFIID interfaceId,
											void** ppInterface );
private:

	CIFXDataBlockQueueX();
	virtual ~CIFXDataBlockQueueX();

	U32	m_uRefCount;

	IFXDataBlockX** m_ppDataBlockList;

	U32 m_uDataBlockListSize;
	U32 m_uDataBlockCount;
	U32 m_uDataBlockCurrent;

	static const U32 m_uInitialListSize;
	static const U32 m_uIncrementListSize;
};

#endif
