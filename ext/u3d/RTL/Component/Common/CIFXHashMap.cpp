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

#include <string.h>
#include "CIFXHashMap.h"
#include "FNVPlusPlus.h"

CIFXHashMap::CIFXHashMap()
{
	m_uRefCount=0;
	m_ppHashTable=NULL;
	m_uHashTableSize=0;
}

CIFXHashMap::~CIFXHashMap()
{
	DeleteTable();
}

U32 CIFXHashMap::AddRef(void)
{
	return ++m_uRefCount;
}

U32 CIFXHashMap::Release(void)
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXHashMap::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXHashMap ||
			 interfaceId == IID_IFXUnknown )
			*ppInterface = ( CIFXHashMap* ) this;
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

IFXRESULT CIFXHashMap::Initialize(U32 uHashSize)
{
	IFXRESULT iResult=IFX_OK;

	if(uHashSize==0)
		iResult=IFX_E_INVALID_RANGE;

	if(IFXSUCCESS(iResult))
	{
		if(m_ppHashTable)
			DeleteTable();

		m_ppHashTable=new HashMapObject*[uHashSize];

		if(m_ppHashTable==NULL)
			iResult=IFX_E_OUT_OF_MEMORY;

		if(IFXSUCCESS(iResult))
		{
			m_uHashTableSize=uHashSize;
			U32 uIndex;
			for(uIndex=0; uIndex<m_uHashTableSize; uIndex++)
				m_ppHashTable[uIndex]=NULL;
		}
	}

	return iResult;
}

IFXRESULT CIFXHashMap::Add(IFXString* pString, U32 uID)
{
	IFXRESULT iResult=IFX_OK;

	if(m_ppHashTable==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(pString==NULL)
		iResult=IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
	{
		U32 uHashIndex=0;
		HashMapObject* pHashEntry=new HashMapObject();
		if(pHashEntry==NULL)
			iResult=IFX_E_OUT_OF_MEMORY;

		if (IFXSUCCESS(iResult))
		{
			pHashEntry->pName=new IFXString(pString);
			if (pHashEntry->pName == NULL)
				iResult=IFX_E_INVALID_POINTER;
			else
				pHashEntry->uID=uID;
				pHashEntry->pNext=NULL;
		}

		if (IFXSUCCESS(iResult))
			iResult=HashFunction(pString, &uHashIndex);

		if (IFXSUCCESS(iResult))
		{
			pHashEntry->pNext=(HashMapObject*)m_ppHashTable[uHashIndex];
			m_ppHashTable[uHashIndex]=pHashEntry;
		}
	}
	return iResult;
}

IFXRESULT CIFXHashMap::Delete(IFXString* pString)
{
	IFXRESULT iResult=IFX_OK;

	if(m_ppHashTable==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(pString==NULL)
		iResult=IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
	{
		U32	uHashIndex;

		iResult=HashFunction(pString, &uHashIndex);
		if(IFXSUCCESS(iResult))
		{

			if(m_ppHashTable[uHashIndex]==NULL)
			{
				iResult=IFX_E_CANNOT_FIND;
			}

			BOOL bFound=FALSE;
			HashMapObject* pCurrent=m_ppHashTable[uHashIndex];
			HashMapObject* pPrevious=m_ppHashTable[uHashIndex];

			if(pCurrent)
			{
				if(pCurrent->pName->Compare(pString)== 0)
				{
					bFound=TRUE;
					m_ppHashTable[uHashIndex]=pCurrent->pNext;
					if(pCurrent->pName)
						delete pCurrent->pName;
					delete pCurrent;
				}
				else
				{

					while(!bFound && pCurrent!=NULL)
					{
						if(pCurrent->pName->Compare(pString)==0)
						{
							bFound=TRUE;
							pPrevious->pNext=pCurrent->pNext;
							if(pCurrent->pName)
								delete pCurrent->pName;
							delete pCurrent;
						}
						else
						{
							pPrevious=pCurrent;
							pCurrent=pCurrent->pNext;
						}
					}
				}
			}
			if(!bFound)
			{
				iResult=IFX_E_CANNOT_FIND;
			}
		}
	}

	return iResult;
}

IFXRESULT CIFXHashMap::Find(IFXString* pString, U32* pID)
{
	IFXRESULT iResult=IFX_OK;

	if(pID==NULL)
		iResult=IFX_E_INVALID_POINTER;

	if(m_ppHashTable==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(pString==NULL)
		iResult=IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
	{
		U32	uHashIndex;
		iResult=HashFunction(pString, &uHashIndex);
		if(IFXSUCCESS(iResult))
		{
			BOOL bFound=IFX_FALSE;
			HashMapObject* pCurrent=m_ppHashTable[uHashIndex];

			while(!bFound && pCurrent!=NULL)
			{
				if(pCurrent->pName->Compare(pString)==0)
					bFound=IFX_TRUE;
				else
					pCurrent=pCurrent->pNext;
			}

			if(bFound)
			{
				*pID=pCurrent->uID;
				iResult=IFX_OK;
			}
			else
			{
				*pID=0;
				iResult=IFX_E_CANNOT_FIND;
			}
		}
	}

	return iResult;
}

IFXRESULT CIFXHashMap::HashFunction(IFXString* pName, U32* pIndex)
{
	IFXRESULT iResult=IFX_OK;

	if(pIndex==NULL)
		iResult=IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
	{
		if(m_uHashTableSize==1)
		{
			*pIndex=0;
		}
		else
		{
			*pIndex = fnv_32_str_with_hash_size(
						( char* ) pName->Raw(),
						FNV1_32A_INIT,
						m_uHashTableSize );
		}
	}

	return iResult;
}

IFXRESULT CIFXHashMap::DeleteTable() {
	IFXRESULT iResult=IFX_OK;

	if( m_ppHashTable )
	{
		HashMapObject*	pCurrent=NULL;
		HashMapObject*	pNext=NULL;
		U32				uIndex;

		for(uIndex=0; uIndex<m_uHashTableSize; uIndex++)
		{
			pCurrent=m_ppHashTable[uIndex];
			m_ppHashTable[uIndex] = NULL;
			while ( pCurrent )
			{
				pNext=pCurrent->pNext;
				if(pCurrent->pName)
					delete pCurrent->pName;

				delete pCurrent;

				pCurrent=pNext;
			}

		}
		delete[] m_ppHashTable;
	}

	return iResult;
}

IFXRESULT IFXAPI_CALLTYPE CIFXHashMap_Factory( IFXREFIID	interfaceId,
								void**		ppInterface )
{
	IFXRESULT	result;

	if ( ppInterface )
	{

		CIFXHashMap	*pComponent	= new CIFXHashMap;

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
