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
// CIFXDataBlockQueueX.cpp
//
// DESCRIPTION:
//     Declaration of CIFXDataBlockQueueX class implementation.
// CIFXDataBlockQueueX is used to hold a list of pointers to IFXDataBlock.
//
//*****************************************************************************

#include "IFXCheckX.h"
#include "CIFXDataBlockQueueX.h"

const U32 CIFXDataBlockQueueX::m_uInitialListSize = 10;
const U32 CIFXDataBlockQueueX::m_uIncrementListSize = 100;

CIFXDataBlockQueueX::CIFXDataBlockQueueX()
{
	m_uRefCount = 0;
	m_ppDataBlockList = NULL;
	m_uDataBlockListSize = 0;
	m_uDataBlockCount = 0;
	m_uDataBlockCurrent = 0;
}

CIFXDataBlockQueueX::~CIFXDataBlockQueueX()
{
	ClearX();
}

void CIFXDataBlockQueueX::ClearX()
{
	IFXDataBlockX **ppTemp = m_ppDataBlockList;
	U32 uCurrent = m_uDataBlockCurrent;
	U32 uCount = m_uDataBlockCount;
	U32 i;

	m_ppDataBlockList = NULL;
	m_uDataBlockListSize = 0;
	m_uDataBlockCurrent = 0;
	m_uDataBlockCount = 0;

	if (NULL != ppTemp) {
		for(i = uCurrent; i < uCount; i++) {
			IFXRELEASE(ppTemp[i]);
		}

		delete [] ppTemp;
		ppTemp = NULL;
	}
}

void CIFXDataBlockQueueX::GetNextBlockX(IFXDataBlockX*& rpDataBlockX, BOOL& rbDone)
{

	if (NULL == m_ppDataBlockList || m_uDataBlockCurrent >= m_uDataBlockCount) {
		rpDataBlockX = NULL;
		rbDone = TRUE;
	} else {

		rpDataBlockX = m_ppDataBlockList[m_uDataBlockCurrent];
		m_ppDataBlockList[m_uDataBlockCurrent] = NULL;
		m_uDataBlockCurrent++;

		rbDone = (m_uDataBlockCurrent >= m_uDataBlockCount);
	}
}

void CIFXDataBlockQueueX::PeekNextBlockX(IFXDataBlockX*& rpDataBlockX)
{

	if (NULL == m_ppDataBlockList || m_uDataBlockCurrent >= m_uDataBlockCount) {
		rpDataBlockX = NULL;
	} else {

		rpDataBlockX = m_ppDataBlockList[m_uDataBlockCurrent];
		if(rpDataBlockX)
			rpDataBlockX->AddRef();
	}
}

void CIFXDataBlockQueueX::AppendBlockX(IFXDataBlockX& rDataBlockX)
{

	if(NULL == m_ppDataBlockList) {
		m_ppDataBlockList = new IFXDataBlockX* [m_uInitialListSize];
		if(NULL == m_ppDataBlockList) {
			IFXCHECKX(IFX_E_OUT_OF_MEMORY);
		}

		m_uDataBlockListSize = m_uInitialListSize;

		U32 i;
		for(i=0;i<m_uDataBlockListSize;i++) {
			m_ppDataBlockList[i] = NULL;
		}
	}

	if(m_uDataBlockCount >= m_uDataBlockListSize) {
		IFXDataBlockX** ppNewList = NULL;
		ppNewList = new IFXDataBlockX* [m_uDataBlockListSize + m_uIncrementListSize];
		if (NULL == ppNewList) {
			IFXCHECKX(IFX_E_OUT_OF_MEMORY);
		}

		m_uDataBlockListSize += m_uIncrementListSize;

		U32 i;
		for(i=0;i<m_uDataBlockCount;i++) {
			ppNewList[i] = m_ppDataBlockList[i];
		}
		for(i=m_uDataBlockCount;i<m_uDataBlockListSize;i++) {
			ppNewList[i] = NULL;
		}

		delete [] m_ppDataBlockList;

		m_ppDataBlockList = ppNewList;
	}

	rDataBlockX.AddRef();
	m_ppDataBlockList[m_uDataBlockCount] = &rDataBlockX;
	m_uDataBlockCount++;
}

void CIFXDataBlockQueueX::CopyX(IFXDataBlockQueueX*& rpDataBlockQueueX)
{
	IFXDECLARELOCAL(CIFXDataBlockQueueX,pNew);

	pNew = new CIFXDataBlockQueueX;
	if(NULL == pNew) {
		IFXCHECKX(IFX_E_OUT_OF_MEMORY);
	}
	pNew->AddRef();

	pNew->m_uDataBlockListSize = this->m_uDataBlockListSize;
	pNew->m_uDataBlockCount = this->m_uDataBlockCount;
	pNew->m_uDataBlockCurrent = this->m_uDataBlockCurrent;

	if(m_uDataBlockListSize > 0) {
		pNew->m_ppDataBlockList = new IFXDataBlockX* [m_uDataBlockListSize];
		if(NULL == pNew->m_ppDataBlockList) {
			IFXCHECKX(IFX_E_OUT_OF_MEMORY);
		}
	}

	U32 i = 0;
	for(i=0;i<m_uDataBlockListSize;i++) {
		pNew->m_ppDataBlockList[i] = this->m_ppDataBlockList[i];
		if(NULL != pNew->m_ppDataBlockList[i]) {
			pNew->m_ppDataBlockList[i]->AddRef();
		}
	}

	rpDataBlockQueueX = (IFXDataBlockQueueX*) pNew;
	pNew->AddRef();

}

U32 CIFXDataBlockQueueX::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXDataBlockQueueX::Release()
{
	if ( 1 == m_uRefCount )
	{
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXDataBlockQueueX::QueryInterface(IFXREFIID interfaceId, void** ppInterface)
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		if (IID_IFXUnknown == interfaceId) {
			*ppInterface = ( IFXUnknown* ) this;
			this->AddRef();
		} else if (IID_IFXDataBlockQueueX == interfaceId) {
			*ppInterface = ( IFXDataBlockQueueX* ) this;
			this->AddRef();
		} else {
			*ppInterface = NULL;
			rc = IFX_E_UNSUPPORTED;
		}
	} else {
		rc = IFX_E_INVALID_POINTER;
	}

	IFXRETURN(rc);
}

IFXRESULT IFXAPI_CALLTYPE CIFXDataBlockQueueX_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {

		CIFXDataBlockQueueX *pComponent = new CIFXDataBlockQueueX;

		if ( pComponent ) {

			pComponent->AddRef();

			rc = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		} else {
			rc = IFX_E_OUT_OF_MEMORY;
		}
	} else {
		rc = IFX_E_INVALID_POINTER;
	}

	IFXRETURN(rc);
}
