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

#include "CIFXSimpleList.h"
#include "IFXMemory.h"

U32 CIFXSimpleList::AddRef(void) {
	return ++m_uRefCount;
}

U32 CIFXSimpleList::Release(void) {
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXSimpleList::QueryInterface( IFXREFIID interfaceId, void** ppInterface ){
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXSimpleList ||
			 interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXSimpleList* ) this;
		else
		{
			*ppInterface = NULL;

			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			( ( IFXUnknown* ) *ppInterface )->AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;

}

IFXRESULT IFXAPI_CALLTYPE CIFXSimpleList_Factory( IFXREFIID	interfaceId,
									void**		ppInterface )
{
	IFXRESULT	result;

	if ( ppInterface )
	{

		CIFXSimpleList	*pComponent	= new CIFXSimpleList;

		if ( pComponent )
		{

			pComponent->AddRef();

			result = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXSimpleList::Initialize(U32 uSize) {
	IFXRESULT iResult=IFX_OK;

	if(m_ppList)
		iResult=IFX_E_ALREADY_INITIALIZED;
	if(uSize==0)
		iResult=IFX_E_INVALID_RANGE;

	if(IFXSUCCESS(iResult)) {
		m_ppList=(IFXUnknown**)IFXAllocate((sizeof(IFXUnknown*)*uSize));
		if(m_ppList==NULL)
			iResult=IFX_E_OUT_OF_MEMORY;
		else {
			U32 i;
			for(i=0;i<uSize;i++)
				m_ppList[i] = NULL;
			m_uLastElement=uSize-1;
		}
	}
	return iResult;
}

IFXRESULT CIFXSimpleList::Add(IFXUnknown* pObject, U32* pIndex) {
	IFXRESULT iResult=IFX_OK;
	if(pObject==NULL || pIndex==NULL)
		iResult=IFX_E_INVALID_POINTER;
	else if(m_ppList==NULL)
		iResult=Initialize(4);

	if(IFXSUCCESS(iResult)) {

		if(m_uCount>m_uLastElement) {
			U32 uNewSize=m_uCount+(m_uCount/2)+1;
			void* pNewList=NULL;
			pNewList=(IFXUnknown**)IFXReallocate(m_ppList, (uNewSize*sizeof(IFXUnknown*)));
			if(pNewList==NULL)
				iResult=IFX_E_OUT_OF_MEMORY;

			if(IFXSUCCESS(iResult)) {
				m_ppList=(IFXUnknown**)pNewList;

				U32 i;
				for(i=m_uCount;i<uNewSize;i++)
					m_ppList[i] = NULL;

				m_uLastElement=uNewSize-1;
			}
		}

		if(IFXSUCCESS(iResult)) {
			m_ppList[m_uCount]=pObject;
			pObject->AddRef();
			*pIndex=m_uCount;
			m_uCount++;
		}
	}

	return iResult;
}

IFXRESULT CIFXSimpleList::Delete(U32 uIndex) {
	IFXRESULT iResult=IFX_OK;
	if(m_ppList==NULL)
		iResult=IFX_E_NOT_INITIALIZED;
	if(uIndex>m_uLastElement)
		iResult=IFX_E_INVALID_RANGE;

	if(IFXSUCCESS(iResult)) {
		IFXRELEASE( m_ppList[ uIndex ] );

		U32 uMoveIndex=uIndex+1;

		while(uMoveIndex<m_uCount && m_ppList[uMoveIndex]!=NULL) {
			m_ppList[uMoveIndex-1]=m_ppList[uMoveIndex];
			uMoveIndex++;
		}

		m_uCount--;
	}
	return iResult;
}

IFXRESULT CIFXSimpleList::Get(U32 uIndex, IFXUnknown** ppObject) {
	IFXRESULT iResult=IFX_OK;
	if(ppObject==NULL)
		iResult=IFX_E_INVALID_POINTER;
	if(m_ppList==NULL)
		iResult=IFX_E_NOT_INITIALIZED;
	if(uIndex>m_uLastElement)
		iResult=IFX_E_INVALID_RANGE;

	if(IFXSUCCESS(iResult)) {
		if(m_ppList[uIndex])
			m_ppList[uIndex]->AddRef();
		*ppObject=m_ppList[uIndex];
	}
	return iResult;
}

IFXRESULT CIFXSimpleList::Set(U32 uIndex, IFXUnknown* pObject) {
	IFXRESULT iResult=IFX_OK;
	if(pObject==NULL)
		iResult=IFX_E_INVALID_POINTER;
	else if(m_ppList==NULL)
		iResult=IFX_E_NOT_INITIALIZED;
	else if(uIndex>m_uLastElement)
		iResult=IFX_E_INVALID_RANGE;

	if(IFXSUCCESS(iResult)) {
		if( !m_ppList[uIndex] )
			m_uCount++;
		else
			IFXRELEASE(m_ppList[uIndex]);
		m_ppList[uIndex]=pObject;
		m_ppList[uIndex]->AddRef();
	}
	return iResult;
}

IFXRESULT CIFXSimpleList::Insert(U32 uIndex, IFXUnknown* pObject) {
	IFXRESULT iResult=IFX_OK;
	U32 index;
	if(pObject==NULL)
		iResult=IFX_E_INVALID_POINTER;
	else if(m_ppList==NULL)
		return Add(pObject, &index);

	if(IFXSUCCESS(iResult)) {

		iResult = Add(pObject, &index);
		if(IFXSUCCESS(iResult)) {

			while ( uIndex < index ) {
				m_ppList[index]=m_ppList[index-1];
				--index;
			}

			m_ppList[uIndex]=pObject;
		}
	}

	return iResult;
}

IFXRESULT CIFXSimpleList::GetCount(U32* pCount) {
	IFXRESULT iResult=IFX_OK;
	if(pCount==NULL)
		iResult=IFX_E_INVALID_POINTER;
	else
		*pCount=m_uCount;
	return iResult;
}

IFXRESULT CIFXSimpleList::Copy(IFXSimpleList* pDestList) {
	IFXRESULT iResult=IFX_OK;
	if(pDestList==NULL)
		iResult=IFX_E_INVALID_POINTER;
	if(m_ppList==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(IFXSUCCESS(iResult)) {
		U32 uIndex=0;
		U32 uDummy=0;
		while(uIndex<m_uCount && IFXSUCCESS(iResult)) {
			iResult=pDestList->Add(m_ppList[uIndex],&uDummy);
			uIndex++;
		}
	}

	return iResult;
}

CIFXSimpleList::CIFXSimpleList() {
	m_uRefCount=0;
	m_ppList=NULL;
	m_uCount=0;
	m_uLastElement=0;
}

CIFXSimpleList::~CIFXSimpleList() {
	if(m_ppList) {
		U32 uIndex=0;

		while(uIndex<m_uCount)
		{
			IFXRELEASE(m_ppList[uIndex]);
			++uIndex;
		}

		IFXDeallocate(m_ppList);
	}
}
