//***************************************************************************
//
//  Copyright (c) 2001 - 2006 Intel Corporation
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

#include "IFXModifierBaseDecoder.h"
#include "IFXCoreCIDs.h"
#include "IFXPalette.h"
#include "IFXCheckX.h"
#include "IFXModifierChain.h"
#include "IFXBlockTypes.h"
#include "IFXModifier.h"
#include "IFXNameMap.h"
#include "IFXBitStreamX.h"

IFXModifierBaseDecoder::IFXModifierBaseDecoder() :
IFXDEFINEMEMBER(m_pCoreServices),
IFXDEFINEMEMBER(m_pDataBlockQueueX),
IFXDEFINEMEMBER(m_pObject)
{
	m_uRefCount = 0;
	m_uLoadId = 0;
}

IFXModifierBaseDecoder::~IFXModifierBaseDecoder()
{
}

void IFXModifierBaseDecoder::InitializeX(const IFXLoadConfig &rLoadConfig)
{

	IFXRELEASE(m_pDataBlockQueueX);
	IFXCHECKX(IFXCreateComponent(
						CID_IFXDataBlockQueueX,
						IID_IFXDataBlockQueueX,
						(void**)&m_pDataBlockQueueX ));

	rLoadConfig.m_pCoreServices->AddRef();
	IFXRELEASE(m_pCoreServices);
	m_pCoreServices = rLoadConfig.m_pCoreServices;
	m_uLoadId = rLoadConfig.m_loadId;
	m_bExternal = rLoadConfig.m_external;
	m_ePalette = rLoadConfig.m_palette;
}

void IFXModifierBaseDecoder::ProcessChainX( IFXDataBlockX &rDataBlockX )
{
	U32 resourceID;

	IFXDECLARELOCAL(IFXSceneGraph,pSceneGraph);
	IFXCHECKX(m_pCoreServices->GetSceneGraph(
									IID_IFXSceneGraph,
									(void**)&pSceneGraph ));

	IFXDECLARELOCAL(IFXPalette,pSGPalette);
	IFXCHECKX(pSceneGraph->GetPalette( m_ePalette, &pSGPalette ));

	if (m_uChainPosition != IFXModifierChain::END_OF_MODCHAIN && m_uChainPosition > 65536)
		return;

	IFXRESULT iResultPaletteFind =
		pSGPalette->Find( &m_stringObjectName, &resourceID );

	if ( IFX_E_CANNOT_FIND == iResultPaletteFind  )
	{
		IFXCHECKX(pSGPalette->Add( &m_stringObjectName, &resourceID ));
	}

	if (m_uChainPosition > 0)
	{

		IFXDECLARELOCAL(IFXModifier,pHeadModifier);
		U32 iResultGetResource = pSGPalette->GetResourcePtr(
													resourceID,
													IID_IFXModifier,
													(void**)&pHeadModifier);

		if(IFXFAILURE(iResultGetResource))
		{

			if( IFXSceneGraph::GENERATOR == m_ePalette )
			{

				IFXCHECKX(IFXCreateComponent(
								CID_IFXAuthorLineSetResource,
								IID_IFXModifier,
								(void**)&pHeadModifier));
			}
			else if ( IFXSceneGraph::NODE == m_ePalette )
			{

				IFXCHECKX(IFXCreateComponent(
								CID_IFXGroup,
								IID_IFXModifier,
								(void**)&pHeadModifier));
			}
			else
			{
				throw IFXException( IFX_E_INVALID_RANGE );
			}

			IFXCHECKX(pHeadModifier->SetSceneGraph(pSceneGraph));

			if (m_bExternal)
				pHeadModifier->SetExternalFlag(TRUE);

			IFXDECLARELOCAL(IFXUnknown,pPlaceholderAsUnknown);
			IFXCHECKX(pHeadModifier->QueryInterface(
											IID_IFXUnknown,
											(void**)&pPlaceholderAsUnknown ));
			IFXCHECKX(pSGPalette->SetResourcePtr( resourceID, pPlaceholderAsUnknown ));
		}

		IFXDECLARELOCAL(IFXModifierChain,pModifierChain);
		IFXCHECKX(pHeadModifier->GetModifierChain(&pModifierChain));

		{
			U32 uModifierCount = 0;
			IFXCHECKX(pModifierChain->GetModifierCount(uModifierCount));
			if (m_uChainPosition != IFXModifierChain::END_OF_MODCHAIN
				&& m_uChainPosition > uModifierCount + 64)
				IFXCHECKX(IFX_E_INVALID_RANGE);
		}

		IFXDECLARELOCAL(IFXModifier,pObjectAsModifier);
		IFXCHECKX(m_pObject->QueryInterface(
									IID_IFXModifier,
									(void**)&pObjectAsModifier ));
		IFXCHECKX(pModifierChain->AddModifier(
									*pObjectAsModifier,
									m_uChainPosition,
									FALSE ));
	}
	else
	{
		IFXASSERT(IFXSceneGraph::GENERATOR == m_ePalette);
		IFXCHECKX(pSGPalette->SetResourcePtr(resourceID, m_pObject));
	}
}

void IFXModifierBaseDecoder::CreateObjectX(IFXDataBlockX &rDataBlockX, IFXREFCID cid)
{
	if (NULL == m_pObject)
	{
		U32 blockType;
		rDataBlockX.GetBlockTypeX(blockType);

		IFXDECLARELOCAL( IFXBitStreamX, pBitStreamX );
		IFXCHECKX(IFXCreateComponent(
							CID_IFXBitStreamX,
							IID_IFXBitStreamX,
							(void**)&pBitStreamX ));
		pBitStreamX->SetDataBlockX( rDataBlockX );

		pBitStreamX->ReadIFXStringX( m_stringObjectName );
		pBitStreamX->ReadU32X( m_uChainPosition );

		if (m_ePalette != IFXSceneGraph::NODE && m_ePalette != IFXSceneGraph::GENERATOR
			&& m_ePalette != IFXSceneGraph::TEXTURE)
			IFXCHECKX(IFX_E_INVALID_RANGE);

		IFXDECLARELOCAL(IFXNameMap, pNameMap);
		m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
		IFXCHECKX(pNameMap->Map(m_uLoadId, m_ePalette, m_stringObjectName));

		IFXCHECKX(IFXCreateComponent( cid, IID_IFXUnknown, (void**)&m_pObject ));
		IFXDECLARELOCAL(IFXMarker,pMarker );
		IFXCHECKX(m_pObject->QueryInterface( IID_IFXMarker, (void**)&pMarker ));
		IFXDECLARELOCAL(IFXSceneGraph,pSceneGraph);
		IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pSceneGraph ));
		IFXCHECKX(pMarker->SetSceneGraph( pSceneGraph ));
		pMarker->SetExternalFlag(m_bExternal);

		ProcessChainX(rDataBlockX);
	}
}
