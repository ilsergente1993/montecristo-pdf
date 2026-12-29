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
#include "CIFXAuthorMeshMap.h"
#include "IFXAuthorMesh.h"
#include "IFXCoreCIDs.h"

IFXRESULT CIFXAuthorMeshMap::Concatenate(IFXAuthorMeshMap* pMapB)
{
	U32 i, j, stop, *mapA, *mapB;

	for(i = 0; i < 6; i++)
	{

		IFXASSERT(pMapB->GetMapSize(i) <= GetMapSize(i));
		stop = GetMapSize(i);
		mapA = GetMap(i);
		mapB = pMapB->GetMap(i);
		for(j = 0; j<stop; j++)
		{
			if(mapA[j] != IFX_BAD_INDEX32)
				mapA[j] = mapB[ mapA[j] ];
		}
	}

	return IFX_OK;
}

IFXAuthorMeshMap* CIFXAuthorMeshMap::Clone()
{
	U32 i;
	IFXRESULT result;
	IFXAuthorMeshMap* pClone = NULL;
	result = IFXCreateComponent(CID_IFXAuthorMeshMap, IID_IFXAuthorMeshMap, (void**)&pClone);
	if (IFXFAILURE(result))
		return NULL;

	for(i = 0; i < 6; i++)
		pClone->SetMapSize(i, GetMapSize(i));

	result = pClone->AllocateMaps();
	if (result != IFX_OK)
	{
		pClone->Release();
		return NULL;
	}

	for(i = 0; i < 6; i++)
		memcpy(pClone->GetMap(i), GetMap(i), sizeof(U32)*GetMapSize(i));

	return pClone;
}

CIFXAuthorMeshMap::CIFXAuthorMeshMap()
{
	m_refCount = 0;
	U32 i;
	for( i = 0; i < 6; i++)
	{
		m_pMaps[i] = NULL;
		m_MapSizes[i] = 0;
	}
}

CIFXAuthorMeshMap::~CIFXAuthorMeshMap()
{
	U32 i;
	for( i = 0; i < 6; i++)
	{
		IFXDELETE_ARRAY(m_pMaps[i]);
		m_MapSizes[i] = 0;
	}
}

IFXRESULT CIFXAuthorMeshMap::Allocate(IFXAuthorMesh* pMesh)
{
	m_MapSizes[0] = pMesh->GetMaxMeshDesc()->NumFaces;
	m_MapSizes[1] = pMesh->GetMaxMeshDesc()->NumPositions;
	m_MapSizes[2] = pMesh->GetMaxMeshDesc()->NumNormals;
	m_MapSizes[3] = pMesh->GetMaxMeshDesc()->NumTexCoords;
	m_MapSizes[4] = pMesh->GetMaxMeshDesc()->NumDiffuseColors;
	m_MapSizes[5] = pMesh->GetMaxMeshDesc()->NumSpecularColors;

	return AllocateMaps();
}

IFXRESULT CIFXAuthorMeshMap::AllocateMaps()
{
	U32 i;
	for( i = 0; i < 6; i++)
	{
		IFXDELETE_ARRAY(m_pMaps[i]);

		if( 0 != m_MapSizes[i] )
		{
			m_pMaps[i] = new U32[m_MapSizes[i]];
			if(m_pMaps[i] == NULL)
			{

				U32 j;
				for ( j = 0; j < i; j++)
					IFXDELETE_ARRAY(m_pMaps[j]);

				return IFX_E_OUT_OF_MEMORY;
			}

			U32 j;
			for( j=0; j < m_MapSizes[i]; j++)
				m_pMaps[i][j] = j;
		}
	}

	return IFX_OK;
}

U32* CIFXAuthorMeshMap::GetFaceMap()
{
	return m_pMaps[0];
}
U32* CIFXAuthorMeshMap::GetPositionMap()
{
	return m_pMaps[1];
}
U32* CIFXAuthorMeshMap::GetNormalMap()
{
	return m_pMaps[2];
}
U32* CIFXAuthorMeshMap::GetTextureMap()
{
	return m_pMaps[3];
}
U32* CIFXAuthorMeshMap::GetDiffuseMap()
{
	return m_pMaps[4];
}
U32* CIFXAuthorMeshMap::GetSpecularMap()
{
	return m_pMaps[5];
}
U32* CIFXAuthorMeshMap::GetMap(U32 mapIndex)
{
	IFXASSERT(mapIndex < 6);
	return m_pMaps[mapIndex];
}
U32 CIFXAuthorMeshMap::GetMapSize(U32 mapIndex)
{
	IFXASSERT(mapIndex < 6);
	return m_MapSizes[mapIndex];
}
void CIFXAuthorMeshMap::SetMapSize(U32 mapIndex, U32 value)
{
	IFXASSERT(mapIndex < 6);
	m_MapSizes[mapIndex] = value;
}

U32 CIFXAuthorMeshMap::AddRef()
{
	return ++m_refCount;
}

U32 CIFXAuthorMeshMap::Release()
{
	if ( !( --m_refCount ) )
	{

		delete this;

		return 0;
	}

	return m_refCount;
}

IFXRESULT CIFXAuthorMeshMap::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT result  = IFX_OK;

	if ( ppInterface )
	{
		if(interfaceId == IID_IFXUnknown)
		{
			*ppInterface = ( IFXUnknown* ) this;
		}
		if ( interfaceId == IID_IFXAuthorMeshMap )
		{
			*ppInterface = ( IFXAuthorMeshMap* ) this;
		}
		else
		{
			*ppInterface = NULL;
			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			AddRef();
	}
	else
	{
		result = IFX_E_INVALID_POINTER;
	}

	return result;
}

IFXRESULT IFXAPI_CALLTYPE CIFXAuthorMeshMap_Factory( IFXREFIID  interfaceId,
									void**   ppInterface )
{
	IFXRESULT result;

	if ( ppInterface )
	{

		CIFXAuthorMeshMap *pComponent = new CIFXAuthorMeshMap;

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
