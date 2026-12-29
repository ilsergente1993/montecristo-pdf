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

#include "IFXPlugin.h"
#include "CIFXGuidHashMap.h"
#include "IFXResultComponentEngine.h"
#include <stdlib.h>

const U32 IFXGUIDHASHMAPSIZE = 127;

CIFXGuidHashMap::CIFXGuidHashMap()
{
	m_pHashTable		= NULL;
	m_uHashTableSize	= 0;
}

CIFXGuidHashMap::~CIFXGuidHashMap()
{

	IFXGUIDHashBucket* pTmpBucket1 = NULL;
	IFXGUIDHashBucket* pTmpBucket2 = NULL;
	U32 uNumBucketsDeleted = 0;

	if (m_pHashTable)
	{

		U32 h;
		for ( h = 0; h < m_uHashTableSize; h++)
		{
			if (m_pHashTable[h].pCompDesc)
				uNumBucketsDeleted++;

			pTmpBucket1 = m_pHashTable[h].pNext;
			while (pTmpBucket1)
			{
				pTmpBucket2 = pTmpBucket1->pNext;
				delete pTmpBucket1;
				pTmpBucket1 = pTmpBucket2;

				uNumBucketsDeleted++;
			}
		}
	}

	delete m_pHashTable;
	m_pHashTable = NULL;
}

IFXRESULT CIFXGuidHashMap::Initialize(
							const U32 numComponents,
							const IFXComponentDescriptor *pCompDescList )
{
	IFXRESULT result = IFX_OK;

	if (IFXSUCCESS(result))
	{
		m_uHashTableSize = IFXGUIDHASHMAPSIZE;
		m_pHashTable = new IFXGUIDHashBucket[m_uHashTableSize];
		if (!m_pHashTable)
			result = IFX_E_OUT_OF_MEMORY;
	}

	if (IFXSUCCESS(result))
	{
		U32 uHe;
		for (  uHe = 0; uHe < m_uHashTableSize; ++uHe )
		{
			m_pHashTable[uHe].pCompDesc = 0;
			m_pHashTable[uHe].pNext = 0;
		}
	}

	if (IFXSUCCESS(result))
	{
		U32 c;
		for ( c = 0; c < numComponents; c++)
		{

			  Add( &pCompDescList[c] );
		}
	}

	return result;
}

IFXRESULT CIFXGuidHashMap::Add( const IFXComponentDescriptor* pCompDesc )
{
	IFXRESULT result = IFX_OK;
	IFXGUIDHashBucket* pHashBucket		= NULL;
	IFXGUIDHashBucket* pPrvHashBucket	= NULL;

	if ( !pCompDesc || !m_pHashTable)
		result = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS (result))
	{
		pHashBucket = FindHashBucket(*(pCompDesc->pComponentId), &pPrvHashBucket);
	}

	if (IFXSUCCESS(result) && !pHashBucket)
	{
		if (!pPrvHashBucket)
			result = IFX_E_UNDEFINED;
		else
		{
			pHashBucket				= new IFXGUIDHashBucket;
			pHashBucket->pNext		= pPrvHashBucket->pNext;
			pHashBucket->pCompDesc	= NULL;
			pPrvHashBucket->pNext	= pHashBucket;
		}
	}

	if (IFXSUCCESS(result))
	{
		if ( 0 == pHashBucket->pCompDesc )
			pHashBucket->pCompDesc = pCompDesc;
		else
		{

			if ( abs(pHashBucket->pCompDesc->Version) < abs(pCompDesc->Version) )
				pHashBucket->pCompDesc = pCompDesc;
		}
	}

	return result;
}

IFXRESULT CIFXGuidHashMap::Delete (const IFXCID& compID)
{
	IFXRESULT result = IFX_OK;
	IFXGUIDHashBucket* pHashBucket		= NULL;
	IFXGUIDHashBucket* pPrvHashBucket	= NULL;

	if (!m_pHashTable)
		result = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS (result))
	{
		pHashBucket = FindHashBucket(compID, &pPrvHashBucket);
	}

	if (IFXSUCCESS(result))
	{

		if (pHashBucket &&
			pHashBucket->pCompDesc &&
			GUIDsEquivalent(*(pHashBucket->pCompDesc->pComponentId), compID))
		{

			if (pPrvHashBucket)
			{
				pPrvHashBucket->pNext = pHashBucket->pNext;
				delete pHashBucket;
				pHashBucket = NULL;
			}
			else
			{

				if (pHashBucket->pNext)
				{
					IFXGUIDHashBucket* pTmpBucket = pHashBucket->pNext;

					pHashBucket->pCompDesc	= pTmpBucket->pCompDesc;
					pHashBucket->pNext		= pTmpBucket->pNext;
					delete pTmpBucket;
					pTmpBucket = NULL;
				}
				else

				{
					pHashBucket->pCompDesc = 0;
				}
			}
		}
		else
        {
			result = IFX_E_GUIDHASHMAP_ID_NOT_FOUND;
        }
	}

	return result;
}

IFXRESULT CIFXGuidHashMap::Find ( const IFXCID& compID, const IFXComponentDescriptor** ppCompDesc) const
{
	IFXRESULT result = IFX_OK;
	IFXGUIDHashBucket* pHashBucket		= NULL;
	IFXGUIDHashBucket* pPrvHashBucket	= NULL;

	if (!ppCompDesc || !m_pHashTable)
		result = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS (result))
	{
		pHashBucket = FindHashBucket(compID, &pPrvHashBucket);
	}

	if (IFXSUCCESS(result))
	{
		if (pHashBucket &&
			pHashBucket->pCompDesc &&
			GUIDsEquivalent (*pHashBucket->pCompDesc->pComponentId, compID))
		{
            *ppCompDesc = pHashBucket->pCompDesc;
		}
		else
		{
			result = IFX_E_GUIDHASHMAP_ID_NOT_FOUND;
		}
	}

	return result;
}

#ifdef IFXGUIDDEBUG

#include <stdio.h>

void CIFXGuidHashMap::Print( )
{
	IFXGUIDHashBucket* pTmpBucket1 = NULL;

	if (m_pHashTable)
	{

		U32 h;
		for ( h = 0; h < m_uHashTableSize; h++)
		{

			if (m_pHashTable[h].pCompDesc)
			{
				printf("hash [%4d]: ", h);

				const IFXCID* pCID = m_pHashTable[h].pCompDesc->pComponentId;
				printf("%.8x ", pCID->A);
				printf("%.4x ", pCID->B);
				printf("%.4x ", pCID->C);
				U32 i;
				for( i = 0; i < 8; ++i ) printf("%.2x ", pCID->D[i]);

				printf("\t%.8x", m_pHashTable[h].pCompDesc->pFactoryFunction );
				printf("\t%.8x", m_pHashTable[h].pCompDesc->pPluginProxy );

				printf("\n\n");
			}

			pTmpBucket1 = m_pHashTable[h].pNext;

			while (pTmpBucket1)
			{
				const IFXCID* pCID = pTmpBucket1->pCompDesc->pComponentId;
				printf("%.8x ", pCID->A);
				printf("%.4x ", pCID->B);
				printf("%.4x ", pCID->C);
				U32 i;
				for( i = 0; i < 8; ++i ) printf("%.2x ", pCID->D[i]);

				pTmpBucket1 = pTmpBucket1->pNext;
			}

		}
		printf("\n\n");
	}
}

#endif

CIFXGuidHashMap::IFXGUIDHashBucket* CIFXGuidHashMap::FindHashBucket(
									const IFXGUID& rCompId,
									IFXGUIDHashBucket** ppPrevBucket) const
{
	U32 uHashIndex = HashFunction(rCompId);

	IFXGUIDHashBucket* pRetValue	= NULL;
	IFXGUIDHashBucket* pHashBucket	= &m_pHashTable[uHashIndex];
	*ppPrevBucket					= NULL;

	if (pHashBucket->pCompDesc)
	{

		if (GUIDsEquivalent(*(pHashBucket->pCompDesc->pComponentId), rCompId))
		{
			pRetValue = pHashBucket;
		}
		else
		{
			do
			{
				IFXASSERT (pHashBucket->pCompDesc);

				*ppPrevBucket = pHashBucket;
				pHashBucket   = pHashBucket->pNext;
			}
			while (pHashBucket &&
				   !GUIDsEquivalent( *(pHashBucket->pCompDesc->pComponentId),
									rCompId ) );

			pRetValue = pHashBucket;
		}
	}
	else
    {
		pRetValue = pHashBucket;
    }

	return pRetValue;
}

BOOL CIFXGuidHashMap::GUIDsEquivalent ( const IFXCID& compID1,
									    const IFXCID& compID2 ) const
{
	return ((compID1.A == compID2.A) &&
			(compID1.B == compID2.B) &&
			(compID1.C == compID2.C) &&
			(compID1.D[0] == compID2.D[0]) &&
			(compID1.D[1] == compID2.D[1]) &&
			(compID1.D[2] == compID2.D[2]) &&
			(compID1.D[3] == compID2.D[3]) &&
			(compID1.D[4] == compID2.D[4]) &&
			(compID1.D[5] == compID2.D[5]) &&
			(compID1.D[6] == compID2.D[6]) &&
			(compID1.D[7] == compID2.D[7]) );
}

U32 CIFXGuidHashMap::HashFunction ( const IFXCID& compID ) const
{
	U32 hashValue = 0;

	IFXHashableGUID  hashableGUID;
	IFXHashableGUID* pTmp;
	pTmp			= (IFXHashableGUID *) &compID;
	hashableGUID	= *pTmp;

	hashValue = (hashableGUID.g1 +
		hashableGUID.g2  +
		hashableGUID.g3  +
		hashableGUID.g4) % m_uHashTableSize;

	return hashValue;
}
