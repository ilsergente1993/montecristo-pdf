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
// CIFXBlockPriorityQueueX.cpp
//
// DESCRIPTION:
//     Declaration of CIFXBlockPriorityQueue class implementation.
// CIFXBlockPriorityQueue is used to hold a list of pointers to IFXDataBlock.
//
//*****************************************************************************

#include "CIFXBlockPriorityQueueX.h"
#include "IFXBitStreamX.h"
#include "IFXCheckX.h"
#include "IFXCoreCIDs.h"
#include "IFXBlockTypes.h"

IFXDataBlockNodeX::IFXDataBlockNodeX()
{
	m_isPriorityNode = FALSE;
	m_priority       = 0xFFFFFFF;
	m_pDataBlock     = NULL;
	m_pNext          = NULL;
	m_pLastPriority  = NULL;
}

IFXDataBlockNodeX::~IFXDataBlockNodeX()
{

	IFXASSERT(m_pDataBlock    == NULL);
	IFXASSERT(m_pNext         == NULL);
	IFXASSERT(m_pLastPriority == NULL);
}

CIFXBlockPriorityQueueX::CIFXBlockPriorityQueueX()
{
	m_uRefCount    = 0;
	m_pQueue     = NULL;
	m_accessing    = FALSE;
}

CIFXBlockPriorityQueueX::~CIFXBlockPriorityQueueX()
{
	ClearX();
}

void CIFXBlockPriorityQueueX::ClearX()
{

	if (m_pQueue)
	{
		IFXDataBlockNodeX *pCurrentNode = m_pQueue;
		IFXDataBlockNodeX *pSoonToDie = NULL;

		while (pCurrentNode)
		{
			pSoonToDie = pCurrentNode;
			pCurrentNode = pCurrentNode->m_pNext;

			if (pSoonToDie->m_isPriorityNode)
			{
				pSoonToDie->m_pLast = NULL;
				pSoonToDie->m_pNextPriority = NULL;
			}

			else
			{
				if (pSoonToDie->m_pDataBlock)
					pSoonToDie->m_pDataBlock->Release();
				pSoonToDie->m_pDataBlock = NULL;
				pSoonToDie->m_pLastPriority = NULL;
			}

			pSoonToDie->m_pNext = NULL;
			delete pSoonToDie;
		}

		m_pQueue = NULL;
	}

	m_accessing = FALSE;
}

void CIFXBlockPriorityQueueX::GetNextBlockX(IFXDataBlockX*& rpDataBlock, BOOL& rbDone)
{
	if (m_pQueue)
	{

		IFXDataBlockNodeX *pNode = m_pQueue;
		m_pQueue = m_pQueue->m_pNext;
		pNode->m_pNext = NULL;

		m_accessing = TRUE;

		if (pNode->m_isPriorityNode)
		{
			IFXBitStreamX* pBitStream = NULL;
			IFXDECLARELOCAL(IFXDataBlockX,pDataBlock);

			IFXCHECKX( IFXCreateComponent(CID_IFXBitStreamX,IID_IFXBitStreamX,(void**)&pBitStream) );

			pBitStream->WriteU32X(pNode->m_priority);

			pBitStream->GetDataBlockX(pDataBlock);

			pDataBlock->SetBlockTypeX(BlockType_FilePriorityUpdateU3D);

			IFXRELEASE(pBitStream);

			if (pDataBlock)
			{

				rpDataBlock = pDataBlock;
				rpDataBlock->AddRef();
				pDataBlock->Release();
				pDataBlock = NULL;
			}

			pNode->m_pLast = NULL;
			pNode->m_pNextPriority = NULL;
			delete pNode;
		}
		else
		{
			rpDataBlock = pNode->m_pDataBlock;
			rpDataBlock->AddRef();
			IFXRELEASE( pNode->m_pDataBlock );

			pNode->m_pLastPriority = NULL;
			delete pNode;
		}

		if (m_pQueue == NULL)
		{
			rbDone = TRUE;
		}
		else
		{
			rbDone = FALSE;
		}
	}
	else
	{
		rbDone = TRUE;
	}
}

void CIFXBlockPriorityQueueX::PeekNextBlockX(IFXDataBlockX*& rpDataBlockX)
{
	IFXCHECKX(IFX_E_UNSUPPORTED);
}

void CIFXBlockPriorityQueueX::AppendBlockX(IFXDataBlockX& rDataBlock)
{

	U32 priority = rDataBlock.GetPriorityX();

	IFXDataBlockNodeX* pPriorityNode = m_pQueue;

	if (pPriorityNode)
	{

		IFXASSERT(pPriorityNode->m_isPriorityNode);

		while (pPriorityNode)
		{
			if (pPriorityNode->m_priority > priority)
			{

				IFXDataBlockNodeX * pTemp = new IFXDataBlockNodeX;
				if (pTemp)
				{
					pTemp->m_isPriorityNode = TRUE;
					pTemp->m_priority = priority;
					pTemp->m_pLast = pTemp;

					pTemp->m_pNextPriority = pPriorityNode;
					pTemp->m_pNext = pPriorityNode;
					m_pQueue = pTemp;
					pPriorityNode = pTemp;
					break;
				}
				else
					IFXCHECKX(IFX_E_OUT_OF_MEMORY);
			}

			else if (pPriorityNode->m_priority == priority)
			{

				break;
			}

			else if ((pPriorityNode->m_pNextPriority == NULL) ||
				(pPriorityNode->m_pNextPriority->m_priority > priority))
			{

				IFXDataBlockNodeX* pTemp = new IFXDataBlockNodeX;
				if (pTemp)
				{
					pTemp->m_isPriorityNode = TRUE;
					pTemp->m_priority = priority;
					pTemp->m_pLast = pTemp;

					pTemp->m_pNextPriority = pPriorityNode->m_pNextPriority;
					pTemp->m_pNext = pPriorityNode->m_pNextPriority;
					pPriorityNode->m_pNextPriority = pTemp;
					pPriorityNode->m_pLast->m_pNext = pTemp;
					pPriorityNode = pTemp;
					break;
				}
				else
					IFXCHECKX(IFX_E_OUT_OF_MEMORY);
			}
			else
			{

				pPriorityNode = pPriorityNode->m_pNextPriority;
			}

		}
	}
	else
	{
		pPriorityNode = new IFXDataBlockNodeX;
		if (pPriorityNode)
		{
			pPriorityNode->m_isPriorityNode = TRUE;
			pPriorityNode->m_priority = priority;
			pPriorityNode->m_pLast = pPriorityNode;
			pPriorityNode->m_pNextPriority = NULL;
			pPriorityNode->m_pNext = NULL;

			m_pQueue = pPriorityNode;
		}
		else
			IFXCHECKX(IFX_E_OUT_OF_MEMORY);

	}

	IFXDataBlockNodeX* pDataNode = NULL;

	IFXASSERT(pPriorityNode);
	IFXASSERT(pPriorityNode->m_priority == priority);

	pDataNode = new IFXDataBlockNodeX;

	if (pDataNode)
	{
		pDataNode->m_isPriorityNode = FALSE;
		pDataNode->m_priority = priority;
		pDataNode->m_pDataBlock = &rDataBlock;
		pDataNode->m_pDataBlock->AddRef();
	}
	else
		IFXCHECKX(IFX_E_OUT_OF_MEMORY);

	pDataNode->m_pNext = pPriorityNode->m_pLast->m_pNext;
	pPriorityNode->m_pLast->m_pNext = pDataNode;
	pDataNode->m_pLastPriority = pPriorityNode;
	pPriorityNode->m_pLast = pDataNode;
}

void CIFXBlockPriorityQueueX::CopyX(IFXDataBlockQueueX*& rpDataBlockQueue)
{
	IFXCHECKX(IFX_E_UNSUPPORTED);
}

U32 CIFXBlockPriorityQueueX::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXBlockPriorityQueueX::Release()
{
	if ( 1 == m_uRefCount ) {
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXBlockPriorityQueueX::QueryInterface( IFXREFIID  interfaceId,
												  void**   ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{
		if ( IID_IFXDataBlockQueueX == interfaceId )
		{
			*ppInterface = (IFXDataBlockQueueX*) this;
			this->AddRef();
		}
		else if ( interfaceId == IID_IFXUnknown )
		{
			*ppInterface = ( IFXUnknown* ) this;
			this->AddRef();
		}
		else
		{
			*ppInterface = NULL;
			rc = IFX_E_UNSUPPORTED;
		}
	}

	else
	{
		rc = IFX_E_INVALID_POINTER;
	}

	IFXRETURN( rc );
}

IFXRESULT IFXAPI_CALLTYPE CIFXBlockPriorityQueueX_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {

		CIFXBlockPriorityQueueX *pComponent = new CIFXBlockPriorityQueueX;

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
