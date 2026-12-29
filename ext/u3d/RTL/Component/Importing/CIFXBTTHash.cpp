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

#include "IFXBlockTypes.h"
#include "CIFXBTTHash.h"
#include "IFXCoreCIDs.h"
#include "IFXRenderingCIDs.h"
#include "IFXImportingCIDs.h"
#include "IFXDebug.h"

IFXBTTHash::IFXBTTHashEntry CIFXBTTHash::m_DefaultBlockTypes[] =
{

	IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_NodeGroupU3D,
		IFXSceneGraph::NODE,
		0,
		&CID_IFXGroupDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_NodeModelU3D,
		IFXSceneGraph::NODE,
		0,
		&CID_IFXModelDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_NodeLightU3D,
		IFXSceneGraph::NODE,
		0,
		&CID_IFXLightDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_NodeViewU3D,
		IFXSceneGraph::NODE,
		0,
		&CID_IFXViewDecoder
		),

		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_GeneratorCLODMeshU3D,
		IFXSceneGraph::GENERATOR,
		0,
		&CID_IFXAuthorCLODDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_GeneratorCLODBaseMeshContinuationU3D,
		IFXSceneGraph::GENERATOR,
		IFXBTTHash::CONTINUATION,
		&CID_IFXAuthorCLODDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_GeneratorCLODProgressiveMeshContinuationU3D,
		IFXSceneGraph::GENERATOR,
		IFXBTTHash::CONTINUATION,
		&CID_IFXAuthorCLODDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_GeneratorPointSetU3D,
		IFXSceneGraph::GENERATOR,
		0,
		&CID_IFXPointSetDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_GeneratorPointSetContinuationU3D,
		IFXSceneGraph::GENERATOR,
		IFXBTTHash::CONTINUATION,
		&CID_IFXPointSetDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_GeneratorLineSetU3D,
		IFXSceneGraph::GENERATOR,
		0,
		&CID_IFXLineSetDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_GeneratorLineSetContinuationU3D,
		IFXSceneGraph::GENERATOR,
		IFXBTTHash::CONTINUATION,
		&CID_IFXLineSetDecoder
		),

		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_Modifier2DGlyphU3D,
		IFXSceneGraph::NODE,
		IFXBTTHash::CHAIN,
		&CID_IFXGlyphGeneratorDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ModifierSubdivisionU3D,
		IFXSceneGraph::NODE,
		IFXBTTHash::CHAIN,
		&CID_IFXSubdivisionModifierDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ModifierAnimationU3D,
		IFXSceneGraph::NODE,
		IFXBTTHash::CHAIN,
		&CID_IFXAnimationModifierDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ModifierBoneWeightsU3D,
		IFXSceneGraph::NODE,
		IFXBTTHash::CHAIN,
		&CID_IFXBoneWeightsModifierDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ModifierShadingU3D,
		IFXSceneGraph::NODE,
		IFXBTTHash::CHAIN,
		&CID_IFXShadingModifierDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ModifierCLODU3D,
		IFXSceneGraph::NODE,
		IFXBTTHash::CHAIN,
		&CID_IFXCLODModifierDecoder
		),

		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ResourceLightU3D,
		IFXSceneGraph::LIGHT,
		0,
		&CID_IFXLightResourceDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ResourceViewU3D,
		IFXSceneGraph::VIEW,
		0,
		&CID_IFXViewResourceDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ResourceLitTextureShaderU3D,
		IFXSceneGraph::SHADER,
		0,
		&CID_IFXShaderLitTextureDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ResourceMaterialU3D,
		IFXSceneGraph::MATERIAL,
		0,
		&CID_IFXMaterialDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ResourceTextureU3D,
		IFXSceneGraph::TEXTURE,
		0,
		&CID_IFXTextureDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ResourceTextureContinuationU3D,
		IFXSceneGraph::TEXTURE,
		IFXBTTHash::CONTINUATION,
		&CID_IFXTextureDecoder
		),
		IFXBTTHash::IFXBTTHashEntry
		(
		BlockType_ResourceMotionU3D,
		IFXSceneGraph::MOTION,
		0,
		&CID_IFXMotionDecoder
		)
};

U32 CIFXBTTHash::m_uDefaultBlockTypeCount =
sizeof(CIFXBTTHash::m_DefaultBlockTypes) / sizeof(IFXBTTHash::IFXBTTHashEntry);

IFXRESULT IFXAPI_CALLTYPE CIFXBTTHash_Factory( IFXREFIID interfaceId,
							  void**    ppInterface )
{
	IFXRESULT rc = IFX_OK ;

	if ( ppInterface )
	{

		CIFXBTTHash *pComponent = new CIFXBTTHash();

		if ( pComponent )
		{

			pComponent->AddRef();

			rc = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}
		else
			rc = IFX_E_OUT_OF_MEMORY;
	}
	else
		rc = IFX_E_INVALID_POINTER;

	return rc;
}

U32 CIFXBTTHash::AddRef(void)
{
	return ++m_uRefCount;
}

U32 CIFXBTTHash::Release(void)
{

	if(m_uRefCount == 1)
	{
		delete this;
		return 0;
	}
	else
		return (--m_uRefCount);
}

IFXRESULT CIFXBTTHash::QueryInterface( IFXREFIID interfaceId,
									  void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXUnknown* ) this;
		else if ( interfaceId == IID_IFXBTTHash )
			*ppInterface = ( IFXBTTHash* ) this;
		else
		{
			*ppInterface = NULL;
			rc = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( rc ) )
			AddRef();
	}
	else
		rc = IFX_E_INVALID_POINTER;

	return rc;
}

IFXINLINE CIFXBTTHash::CIFXBTTHash()
{
	m_uRefCount     = 0;
	m_pHashTable    = NULL;
	m_uHashTableSize  = 0;
}

IFXINLINE CIFXBTTHash::~CIFXBTTHash()
{

	ClearHash();
}

IFXINLINE void CIFXBTTHash::ClearHash()
{
	U32 h = 0 ;
	IFXHashU32Link* pTmpLink1 = NULL;
	IFXHashU32Link* pTmpLink2 = NULL;

	U32 uNumLinksDeleted = 0;
	U32 uNumEntriesDeleted = 0 ;

	if (m_pHashTable)
	{

		for (h = 0; h < m_uHashTableSize; h++)
		{
			if (m_pHashTable[h].pEntry)
			{

				delete m_pHashTable[h].pEntry ;
				uNumEntriesDeleted++ ;
			}

			pTmpLink1 = m_pHashTable[h].pNext;

			while (pTmpLink1)
			{
				pTmpLink2 = pTmpLink1->pNext;

				if (pTmpLink1->pEntry)
				{

					delete pTmpLink1->pEntry ;
					uNumEntriesDeleted++ ;
				}

				delete pTmpLink1;
				uNumLinksDeleted++;

				pTmpLink1 = pTmpLink2;
			}
		}
	}

	delete m_pHashTable;

	uNumLinksDeleted += m_uHashTableSize ;

	m_pHashTable = NULL;
	m_uHashTableSize = 0 ;

	return ;

}

IFXINLINE IFXRESULT CIFXBTTHash::Initialize()
{
	IFXRESULT rc = IFX_OK;

	U32 uInitialHashSize = 2*m_uDefaultBlockTypeCount ;

	ClearHash();

	rc = Initialize( uInitialHashSize,
		m_uDefaultBlockTypeCount,
		m_DefaultBlockTypes );

	return rc;
}

IFXINLINE IFXRESULT CIFXBTTHash::Initialize( U32  uHashSize,
											U32  numEntries,
											const IFXBTTHashEntry* pEntryList)
{
	IFXRESULT rc = IFX_OK;
	U32 i = 0;

	ClearHash();

	if (0 == uHashSize)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		m_uHashTableSize = uHashSize;
		m_pHashTable = new IFXHashU32Link[m_uHashTableSize];
		if (!m_pHashTable)
			rc = IFX_E_OUT_OF_MEMORY ;
	}

	if (IFXSUCCESS(rc))
	{
		for (i = 0; i < m_uHashTableSize; i++)
		{
			m_pHashTable[i].pEntry  = NULL;
			m_pHashTable[i].pNext = NULL;
		}
	}

	if (IFXSUCCESS(rc))
	{
		if ( (numEntries > 0) && (NULL == pEntryList) )
			rc = IFX_E_INVALID_POINTER ;

		if (IFXSUCCESS(rc))
		{
			for (i = 0; (i < numEntries) && (IFXSUCCESS(rc)); i++)
				rc = Add(&pEntryList[i]);
		}
	}

	return rc;
}

IFXINLINE U32 CIFXBTTHash::HashFunction (U32 uKey)
{
	U32 hashValue = 0;

	hashValue = (uKey) % m_uHashTableSize;

	return hashValue;
}

IFXINLINE CIFXBTTHash::IFXHashU32Link*
CIFXBTTHash::FindHashLink( U32 uKey, IFXHashU32Link** ppPrevLink)
{
	IFXRESULT rc = IFX_OK ;

	U32 uHashIndex = 0 ;
	IFXHashU32Link* pLinkUsed = NULL ;
	IFXHashU32Link* pHashLink = NULL ;

	if (NULL == ppPrevLink)
		rc = IFX_E_INVALID_POINTER ;
	else
		*ppPrevLink = NULL;

	if (IFXSUCCESS(rc))
		uHashIndex = HashFunction(uKey);

	pHashLink = &m_pHashTable[uHashIndex];

	if (pHashLink->pEntry)
	{

		if (pHashLink->pEntry->blockType == uKey)
			pLinkUsed = pHashLink;

		else
		{
			do
			{
				*ppPrevLink = pHashLink;
				pHashLink = pHashLink->pNext;
			}
			while (pHashLink && (pHashLink->pEntry) && (pHashLink->pEntry->blockType != uKey) );

			pLinkUsed = pHashLink;
		}
	}
	else
		pLinkUsed = pHashLink;

	return pLinkUsed;
}

IFXINLINE IFXRESULT CIFXBTTHash::Add( const IFXBTTHashEntry* pEntry)
{
	IFXRESULT rc = IFX_OK;
	IFXHashU32Link* pHashLink   = NULL;
	IFXHashU32Link* pPrvHashLink  = NULL;

	if ( (NULL == pEntry) || (NULL == m_pHashTable))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
		pHashLink = FindHashLink(pEntry->blockType, &pPrvHashLink);

	if ((IFXSUCCESS(rc)) && (NULL == pHashLink))
	{

		if (NULL == pPrvHashLink)
			rc = IFX_E_UNDEFINED;
		else
		{
			pHashLink = new IFXHashU32Link;

			if (NULL == pHashLink)
				rc = IFX_E_OUT_OF_MEMORY ;
			else
			{

				pHashLink->pNext  = pPrvHashLink->pNext;
				pHashLink->pEntry = NULL;
				pPrvHashLink->pNext = pHashLink;
			}
		}
	}

	if (IFXSUCCESS(rc))
	{

		if (pHashLink->pEntry)
		{

			IFXASSERT (0);
		}

		pHashLink->pEntry = new IFXBTTHashEntry ;

		if (NULL == pHashLink->pEntry)
			rc = IFX_E_OUT_OF_MEMORY;
		else
		{
			pHashLink->pEntry->blockType  = pEntry->blockType ;
			pHashLink->pEntry->paletteType  = pEntry->paletteType ;
			pHashLink->pEntry->flags    = pEntry->flags ;
			pHashLink->pEntry->decoderCID = pEntry->decoderCID ;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT CIFXBTTHash::Delete (U32 uKey)
{
	IFXRESULT rc = IFX_OK;
	IFXHashU32Link* pHashLink   = NULL;
	IFXHashU32Link* pPrvHashLink  = NULL;

	if (!m_pHashTable)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS (rc))
		pHashLink = FindHashLink(uKey, &pPrvHashLink);

	if (IFXSUCCESS(rc))
	{

		if (pHashLink && pHashLink->pEntry && (uKey == pHashLink->pEntry->blockType))
		{

			if (pPrvHashLink)
			{
				pPrvHashLink->pNext = pHashLink->pNext;

				delete pHashLink->pEntry ;

				delete pHashLink;
				pHashLink = NULL;
			}

			else
			{

				if (pHashLink->pNext)
				{
					IFXHashU32Link* pTmpLink = pHashLink->pNext;

					delete pHashLink->pEntry ;
					pHashLink->pEntry = pTmpLink->pEntry ;
					pHashLink->pNext  = pTmpLink->pNext ;
					delete pTmpLink ;
					pTmpLink = NULL ;
				}

				else
				{
					delete pHashLink->pEntry ;
					pHashLink->pNext = NULL ;
				}
			}
		}
		else
			rc = IFX_E_HASHMAPU32_ID_NOT_FOUND;
	}

	return rc;
}

IFXINLINE IFXRESULT CIFXBTTHash::Find ( U32 uKey,
									   IFXBTTHashEntry* pEntry)
{
	IFXRESULT rc = IFX_OK;
	IFXHashU32Link* pHashLink   = NULL;
	IFXHashU32Link* pPrvHashLink  = NULL;

	if (!pEntry || !m_pHashTable)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS (rc))
		pHashLink = FindHashLink(uKey, &pPrvHashLink);

	if (IFXSUCCESS(rc))
	{

		if (pHashLink && pHashLink->pEntry && (uKey == pHashLink->pEntry->blockType))
		{

			pEntry->blockType = pHashLink->pEntry->blockType;
			pEntry->paletteType = pHashLink->pEntry->paletteType;
			pEntry->flags   = pHashLink->pEntry->flags;
			pEntry->decoderCID  = pHashLink->pEntry->decoderCID;
		}

		else
			rc = IFX_E_HASHMAPU32_ID_NOT_FOUND;
	}

	return rc;
}
