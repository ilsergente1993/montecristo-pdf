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

#include "CIFXWriteManager.h"
#include "IFXSceneGraph.h"
#include "IFXPalette.h"
#include "IFXBitStreamX.h"
#include "IFXMarkerX.h"
#include "IFXModifierChain.h"
#include "IFXExportingCIDs.h"
#include "IFXCoreCIDs.h"
#include "IFXException.h"
#include "IFXCheckX.h"
#include "IFXBlockTypes.h"
#include "IFXModifier.h"

CIFXWriteManager::CIFXWriteManager() :
	m_uRefCount(0),
	IFXDEFINEMEMBER(m_pScenegraph),
	IFXDEFINEMEMBER(m_pCoreServices),
	IFXDEFINEMEMBER(m_pPriorityQueue),
	IFXDEFINEMEMBER(m_pBlockWriter),
	m_ExportOptions(IFXEXPORT_NONE)
{
	m_newObjectBlockType = 0x00000100;
	m_extCIDs.Clear();
}

CIFXWriteManager::~CIFXWriteManager()
{

	m_extCIDs.Clear();
}

IFXRESULT IFXAPI_CALLTYPE CIFXWriteManager_Factory( IFXREFIID interfaceId,
								   void**    ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXWriteManager *pComponent = new CIFXWriteManager;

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

U32 CIFXWriteManager::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXWriteManager::Release()
{
	if ( !(--m_uRefCount) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXWriteManager::QueryInterface( IFXREFIID interfaceId,
										   void**    ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXWriteManager )
		{
			*ppInterface = (IFXWriteManager*) this;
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

	return rc;
}

IFXRESULT CIFXWriteManager::Initialize( IFXCoreServices *pCoreServices )
{
	IFXRESULT rc = IFX_OK;

	try
	{

		if ( NULL == pCoreServices )
			IFXCHECKX( IFX_E_INVALID_POINTER );

		if ( NULL != m_pCoreServices )
			IFXCHECKX( IFX_E_ALREADY_INITIALIZED );

		m_pCoreServices = pCoreServices;
		m_pCoreServices->AddRef();

		IFXCHECKX( m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**) &m_pScenegraph ) );
	}

	catch ( IFXException e )
	{
		rc = e.GetIFXResult();
	}

	IFXRETURN( rc );
}

IFXRESULT CIFXWriteManager::Write( IFXWriteBuffer* pWriteBuffer, IFXExportOptions eExportOptions )
{
	IFXRESULT rc = IFX_OK;
	IFXDECLARELOCAL(IFXWriteBufferX,pWriteBufferX);

	try
	{

		if ( NULL == pWriteBuffer )
			IFXCHECKX( IFX_E_INVALID_POINTER );

		if ( NULL == m_pCoreServices )
			IFXCHECKX( IFX_E_NOT_INITIALIZED );

		IFXRELEASE( m_pBlockWriter );
		IFXCHECKX( IFXCreateComponent( CID_IFXBlockWriterX, IID_IFXBlockWriterX, (void**) &m_pBlockWriter ) );
		IFXCHECKX( pWriteBuffer->QueryInterface( IID_IFXWriteBufferX, (void**)&pWriteBufferX ) );
		m_pBlockWriter->InitializeX( *m_pCoreServices, *pWriteBufferX );

		IFXRELEASE( m_pPriorityQueue );
		IFXCHECKX(IFXCreateComponent(CID_IFXBlockPriorityQueueX, IID_IFXDataBlockQueueX, (void**)&m_pPriorityQueue));

		m_ExportOptions = eExportOptions;

		if ( eExportOptions & IFXEXPORT_NODE_HIERARCHY )
		{
			PutPalette( IFXSceneGraph::NODE );
		}
		if ( eExportOptions & IFXEXPORT_GEOMETRY )
		{
			PutPalette( IFXSceneGraph::GENERATOR );
		}
		if ( eExportOptions & IFXEXPORT_TEXTURES )
		{
			PutPalette( IFXSceneGraph::TEXTURE );
		}
		if ( eExportOptions & IFXEXPORT_ANIMATION )
		{
			PutPalette( IFXSceneGraph::MOTION );
		}
		if ( eExportOptions & IFXEXPORT_SHADERS )
		{
			PutPalette( IFXSceneGraph::SHADER );
		}
		if ( eExportOptions & IFXEXPORT_MATERIALS )
		{
			PutPalette( IFXSceneGraph::MATERIAL );
		}
		if ( eExportOptions & IFXEXPORT_LIGHTS )
		{
			PutPalette( IFXSceneGraph::LIGHT );
		}
		if ( eExportOptions & IFXEXPORT_VIEWS )
		{
			PutPalette( IFXSceneGraph::VIEW );
		}
		if ( eExportOptions & IFXEXPORT_FILEREFERENCES )
		{
			PutPalette( IFXSceneGraph::FILE_REFERENCE );
		}

		WriteQueueX();

		m_ExportOptions = IFXEXPORT_NONE;

		IFXRELEASE( m_pPriorityQueue );
		IFXRELEASE( m_pBlockWriter );
	}
	catch(IFXException e)
	{
		rc = e.GetIFXResult();

		IFXRELEASE( m_pPriorityQueue );
		IFXRELEASE( m_pBlockWriter );
	}
	catch(...)
	{
		IFXRELEASE( m_pPriorityQueue );
		IFXRELEASE( m_pBlockWriter );

		throw;
	}

	IFXRETURN( rc );
}

IFXRESULT CIFXWriteManager::SetQualityFactor( U32       uQualityFactor,
											 IFXExportOptions  ePalettes )
{
	IFXRESULT rc = IFX_OK;

	try
	{
		if ( ePalettes & IFXEXPORT_ANIMATION )
		{
			SetQualityOnPalette( uQualityFactor, IFXSceneGraph::MOTION );
		}

		if ( ePalettes & IFXEXPORT_GEOMETRY )
		{
			SetQualityOnPalette( uQualityFactor, IFXSceneGraph::GENERATOR );
		}

		if ( ePalettes & IFXEXPORT_MATERIALS )
		{
			SetQualityOnPalette( uQualityFactor, IFXSceneGraph::MATERIAL );
		}

		if ( ePalettes & IFXEXPORT_NODE_HIERARCHY )
		{
			SetQualityOnPalette( uQualityFactor, IFXSceneGraph::NODE );
		}

		if ( ePalettes & IFXEXPORT_SHADERS )
		{
			SetQualityOnPalette( uQualityFactor, IFXSceneGraph::SHADER );
		}

		if ( ePalettes & IFXEXPORT_TEXTURES )
		{
			SetQualityOnPalette( uQualityFactor, IFXSceneGraph::TEXTURE );
		}
	}
	catch ( IFXException e )
	{
		rc = e.GetIFXResult();
	}
	catch ( ... )
	{
		throw;
	}

	IFXRETURN( rc );
}

void CIFXWriteManager::SetQualityOnPalette( U32             uQualityFactor,
										   IFXSceneGraph::EIFXPalette  ePalette )
{
	IFXRESULT rc = IFX_OK;
	IFXPalette* pPalette = NULL;
	IFXMarkerX* pResource = NULL;
	U32     uPaletteIndex = 0;

	try
	{
		if ( NULL == m_pScenegraph )
			IFXCHECKX( IFX_E_NOT_INITIALIZED );

		IFXCHECKX( m_pScenegraph->GetPalette( ePalette, &pPalette ) );

		IFXCHECKX( pPalette->First( &uPaletteIndex ) );

		while ( IFXSUCCESS(rc) )
		{
			if ( IFXSUCCESS(rc) )
				rc = pPalette->GetResourcePtr( uPaletteIndex, IID_IFXMarkerX, (void**)&pResource );

			if ( IFXSUCCESS(rc) && pResource )
				pResource->SetQualityFactorX( uQualityFactor );

			IFXRELEASE( pResource );

			if ( IFXSUCCESS(rc) || IFX_E_PALETTE_NULL_RESOURCE_POINTER == rc )
				rc = pPalette->Next( &uPaletteIndex );
		}

		if ( IFX_E_PALETTE_INVALID_ENTRY == rc )
			rc = IFX_OK;

		IFXRELEASE( pPalette );
	}

	catch ( ... )
	{
		IFXRELEASE( pResource );
		IFXRELEASE( pPalette );

		throw;
	}
}

void CIFXWriteManager::ComponentIsMarkedForWrite( IFXUnknown* pInUnknown,
												 BOOL*     pbOutMarked )
{
	IFXMarker*  pMarker = NULL;

	try
	{

		if ( NULL == pInUnknown || NULL == pbOutMarked )
			IFXCHECKX( IFX_E_INVALID_POINTER );

		IFXCHECKX( pInUnknown->QueryInterface( IID_IFXMarker, (void**)&pMarker ) );

		if ( pMarker )
		{
			IFXCHECKX( pMarker->Marked( pbOutMarked ) );
			if (m_ExportOptions & IFXEXPORT_FILEREFERENCES) {
				BOOL bExternalFlag;
				pMarker->GetExternalFlag(&bExternalFlag);
				*pbOutMarked &= !bExternalFlag;
			}
			IFXRELEASE( pMarker );
		}
	}

	catch ( ... )
	{
		IFXRELEASE( pMarker );
		throw;
	}
}

void CIFXWriteManager::HandleExtensionsX( IFXEncoderX *pEncoder, IFXDataBlockQueueX *pDBQueue )
{

	if( pEncoder )
	{
		IFXDECLARELOCAL( IFXExtensionEncoderX, pEncExt );
		if( IFXSUCCESS( pEncoder->QueryInterface( IID_IFXExtensionEncoderX, (void**)&pEncExt ) ) )
		{
			IFXExtensionData extData;
			pEncExt->GetExtensionDataX( extData );

			IFXCID cid = extData.m_cid;
			BOOL isRegistered = FALSE;

			U32 i, f, limit = m_extCIDs.GetNumberElements();

			for( f = 0; f < limit && !isRegistered; f++ )
			{
				if( cid == m_extCIDs.GetElement(f).m_cid )
					isRegistered = TRUE;
			}

			U32 totalBlocksCount = extData.m_continuationBlockTypesCount + 1;

			if( isRegistered )
			{

				pEncExt->SetBlockTypesX( m_extCIDs.GetElement(f-1).m_blockTypes, totalBlocksCount );
			}
			else
			{

				IFXExtBlocktype &extBT = m_extCIDs.CreateNewElement();
				extBT.m_cid = cid;
				extBT.m_blocksCount = totalBlocksCount;

				if( extBT.m_blockTypes != NULL )
					delete extBT.m_blockTypes;

				extBT.m_blockTypes = new U32[totalBlocksCount];

				for( i = 0; i < totalBlocksCount; i++ )
					extBT.m_blockTypes[i] = m_newObjectBlockType++;

				pEncExt->SetBlockTypesX( extBT.m_blockTypes, totalBlocksCount );

				CreateNewObjectDeclarationBlockX( extBT.m_blockTypes, &extData, *pDBQueue );
			}
		}
	}
}

void CIFXWriteManager::CreateNewObjectDeclarationBlockX( U32 *blockTypes, IFXExtensionData *pExtData,
														IFXDataBlockQueueX& rDataBlockQueue )
{
	IFXDECLARELOCAL( IFXDataBlockX, pDataBlock );
	IFXDECLARELOCAL( IFXBitStreamX, pBitStream );

	try
	{
		if( blockTypes == NULL || pExtData == NULL )
			IFXCHECKX( IFX_E_INVALID_POINTER );

		IFXCHECKX( IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pBitStream ) );
		pBitStream->WriteIFXStringX( pExtData->m_extensionName );

		pBitStream->WriteU32X( pExtData->m_modifierType );

		IFXCID cid = pExtData->m_cid;

		pBitStream->WriteU32X( cid.A );
		pBitStream->WriteU16X( cid.B );
		pBitStream->WriteU16X( cid.C );

		U32 f;
		for( f = 0; f < 8; f++ )
		{
			pBitStream->WriteU8X( cid.D[f] );
		}

		if( blockTypes[0] < 0x00000100 || blockTypes[0] > 0x00FFFFFF )
			IFXCHECKX( IFX_E_NOT_INITIALIZED );

		pBitStream->WriteU32X( blockTypes[0] );

		pBitStream->WriteU32X( pExtData->m_continuationBlockTypesCount );

		for( f = 0; f < pExtData->m_continuationBlockTypesCount; f++ )
		{
			if( blockTypes[f+1] < 0x00000100 || blockTypes[f+1] > 0x00FFFFFF )
				IFXCHECKX( IFX_E_NOT_INITIALIZED );
			pBitStream->WriteU32X( blockTypes[f+1] );
		}

		pBitStream->WriteIFXStringX( pExtData->m_vendorName );

		pBitStream->WriteU32X( pExtData->m_extensionURLCount );

		for( f = 0; f < pExtData->m_extensionURLCount; f++ )
		{
			pBitStream->WriteIFXStringX( pExtData->m_extensionURLs[f] );
		}

		pBitStream->WriteIFXStringX( pExtData->m_extensionInfo );

		pBitStream->GetDataBlockX(pDataBlock);

		pDataBlock->SetBlockTypeX( BlockType_FileNewObjectTypeU3D );

		pDataBlock->SetPriorityX(0);

		rDataBlockQueue.AppendBlockX(*pDataBlock);
	}
	catch ( ... )
	{
		throw;
	}
}

void CIFXWriteManager::PutPalette( IFXSceneGraph::EIFXPalette ePalette )
{
	IFXRESULT     rc = IFX_OK;
	IFXDECLARELOCAL(IFXPalette,pPalette);
	IFXDECLARELOCAL(IFXMarkerX,pObject);
	IFXDECLARELOCAL(IFXEncoderX,pEncoder);
	IFXDECLARELOCAL(IFXModifierChain,pModChain);
	IFXDECLARELOCAL(IFXModifier,pModifier);
	IFXDECLARELOCAL(IFXModifier,pModifierInChain);
	IFXDECLARELOCAL(IFXMarkerX,pModAsMarker);
	IFXDECLARELOCAL(IFXEncoderX,pModEncoder);

	if (IFXSceneGraph::FILE_REFERENCE == ePalette)
		IFXCHECKX( m_pCoreServices->GetFileReferencePalette( &pPalette ) );
	else
		IFXCHECKX( m_pScenegraph->GetPalette( ePalette, &pPalette ) );

	F64 units;
	IFXCHECKX(m_pCoreServices->GetUnits(units));

	U32 i = 0;
	IFXString sName;

	rc = pPalette->First( &i );

	while ( IFXSUCCESS(rc) )
	{
		IFXCHECKX( pPalette->GetName( i, &sName ) );

		rc = pPalette->GetResourcePtr( i, IID_IFXMarkerX, (void**)&pObject );

		if ( IFXSUCCESS(rc) )
		{
			BOOL bMarked = FALSE;
			if (IFXSceneGraph::FILE_REFERENCE == ePalette)
				bMarked = m_ExportOptions & IFXEXPORT_FILEREFERENCES;
			else
				ComponentIsMarkedForWrite( pObject, &bMarked );

			if ((i != 0)&& bMarked)
			{
				pObject->GetEncoderX( pEncoder );
				if (pEncoder) {

					U32 uModCount = 0;
					pModChain = NULL;
					pModifier = NULL;
					rc = pObject->QueryInterface( IID_IFXModifier, (void**)&pModifier );
					if ( IFXSUCCESS(rc) && pModifier ) {
						rc = pModifier->GetModifierChain( &pModChain );
						if ( IFX_E_CANNOT_FIND == rc )
							rc = IFX_E_UNSUPPORTED;
						if (IFXSUCCESS(rc))
							IFXCHECKX( pModChain->GetModifierCount( uModCount ) );
						if (uModCount <= 0)
							rc = IFX_E_UNSUPPORTED;
					}

					if (IFXSUCCESS(rc)) {
						BOOL done;
						IFXDECLARELOCAL(IFXDataBlockQueueX, pModifierDeclarationQueue);
						IFXDECLARELOCAL(IFXBlockWriterX, pBlockWriterX);
						IFXDECLARELOCAL(IFXBitStreamX, pBitStreamX);
						IFXDECLARELOCAL(IFXDataBlockX, pModChainBlockX);
						IFXDECLARELOCAL(IFXWriteBufferX, pWriteBufferX);

						IFXCHECKX(IFXCreateComponent(CID_IFXBlockPriorityQueueX, IID_IFXDataBlockQueueX, (void**)&pModifierDeclarationQueue));
						IFXCHECKX(IFXCreateComponent(CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pBitStreamX));

						U32 uPosition = 0, length = 0;
						IFXString sModChainName = sName;
						pBitStreamX->WriteIFXStringX(sModChainName);
						IFXCHECKX( sModChainName.GetLengthU8( &length ) );

						uPosition += 2 + length;

						U32 uChainType = (U32)-1;
						if (ePalette == IFXSceneGraph::NODE) uChainType = IFXModifierChain::NODE;
						if (ePalette == IFXSceneGraph::GENERATOR) uChainType = IFXModifierChain::RESOURCE;
						if (ePalette == IFXSceneGraph::TEXTURE) uChainType = IFXModifierChain::TEXTURE;
						pBitStreamX->WriteU32X(uChainType);
						uPosition += 4;

						U32 uAttributes = 0;
						pBitStreamX->WriteU32X(uAttributes);
						uPosition += 4;
						if (uAttributes & 0x00000001) {

							F32 tmp = 0;
							pBitStreamX->WriteF32X(tmp);
							pBitStreamX->WriteF32X(tmp);
							pBitStreamX->WriteF32X(tmp);
							pBitStreamX->WriteF32X(tmp);
							uPosition += 4*4;
						}
						if (uAttributes & 0x00000002) {

							F32 tmp = 0;
							pBitStreamX->WriteF32X(tmp);
							pBitStreamX->WriteF32X(tmp);
							pBitStreamX->WriteF32X(tmp);
							pBitStreamX->WriteF32X(tmp);
							pBitStreamX->WriteF32X(tmp);
							pBitStreamX->WriteF32X(tmp);
							uPosition += 4*6;
						}

						U32 uPadding = (4-((2 + length) & 3)) & 3;
						uPosition += uPadding;
						while (uPadding-- > 0)
							pBitStreamX->WriteU8X(0);

						pBitStreamX->WriteU32X(0);
						uPosition += 4;

						pBitStreamX->GetDataBlockX(pModChainBlockX);
						IFXCHECKX(pModChainBlockX->QueryInterface(IID_IFXWriteBufferX, (void**)&pWriteBufferX));

						IFXCHECKX(IFXCreateComponent(CID_IFXBlockWriterX, IID_IFXBlockWriterX, (void**)&pBlockWriterX));
						pBlockWriterX->InitializeX(*m_pCoreServices, *pWriteBufferX, uPosition);

						U32 uModifierCount = 0;

						HandleExtensionsX( pEncoder, m_pPriorityQueue );

						pEncoder->EncodeX( sName, *pModifierDeclarationQueue, units );

						done = FALSE;
						while (!done) {
							IFXDECLARELOCAL(IFXDataBlockX, pBlockX);
							pModifierDeclarationQueue->GetNextBlockX(pBlockX, done);
							if (pBlockX != NULL) {
								U32 bt = 0;
								pBlockX->GetBlockTypeX(bt);
								if (bt == BlockType_FilePriorityUpdateU3D) continue;
								if (pBlockX->GetPriorityX() > 0)
									m_pPriorityQueue->AppendBlockX(*pBlockX);
								else {
									pBlockWriterX->WriteBlockX(*pBlockX);
									uModifierCount++;
								}
							}
						};

						U32 uModIndex;
						for (  uModIndex = 1; IFXSUCCESS(rc) && uModIndex < uModCount; uModIndex++ )
						{
							IFXCHECKX( pModChain->GetModifier( uModIndex, pModifierInChain ) );
							IFXCHECKX( pModifierInChain->QueryInterface( IID_IFXMarkerX, (void**)&pModAsMarker ) );

							pModAsMarker->GetEncoderX( pModEncoder );
							if (pModEncoder) {
								IFXDECLARELOCAL(IFXDataBlockX, pBlockX);
								pModEncoder->InitializeX( *m_pCoreServices );

								HandleExtensionsX( pModEncoder, pModifierDeclarationQueue );

								pModEncoder->EncodeX( sName, *pModifierDeclarationQueue, units );
								U32 bt = 0;
								do {
									IFXRELEASE(pBlockX);
									pModifierDeclarationQueue->GetNextBlockX(pBlockX, done);
									pBlockX->GetBlockTypeX(bt);
									if( bt == BlockType_FileNewObjectTypeU3D )
										m_pPriorityQueue->AppendBlockX(*pBlockX);

									if( bt != BlockType_FilePriorityUpdateU3D
										&& bt != BlockType_FileNewObjectTypeU3D && !done )
										pBlockWriterX->WriteBlockX(*pBlockX);

								} while ( bt == BlockType_FilePriorityUpdateU3D
									|| bt == BlockType_FileNewObjectTypeU3D || !done );

								pBlockWriterX->WriteBlockX(*pBlockX);
								uModifierCount++;
							}

							IFXRELEASE( pModifierInChain );
							IFXRELEASE( pModAsMarker );
							IFXRELEASE( pModEncoder );
						}

						SWAP32_IF_BIGENDIAN(uModifierCount);
						pWriteBufferX->WriteX((U8*)&uModifierCount, uPosition-4, 4);
						SWAP32_IF_BIGENDIAN(uModifierCount);
						pModChainBlockX->SetBlockTypeX(BlockType_FileModifierChainU3D);
						pModChainBlockX->SetPriorityX(0);
						m_pPriorityQueue->AppendBlockX(*pModChainBlockX);

					}
					else if ( IFX_E_UNSUPPORTED == rc )
					{

						HandleExtensionsX( pEncoder, m_pPriorityQueue );

						pEncoder->EncodeX( sName, *m_pPriorityQueue, units );
						rc = IFX_OK;
					}

					IFXRELEASE( pModifier );
					IFXRELEASE( pModChain );
					IFXRELEASE( pEncoder );
				}
			}
		}

		IFXRELEASE( pObject );

		if ( IFXSUCCESS(rc) || IFX_E_PALETTE_NULL_RESOURCE_POINTER == rc )
			rc = pPalette->Next( &i );
	}

	if ( rc == IFX_E_PALETTE_INVALID_ENTRY )
		rc = IFX_OK;

	IFXRELEASE( pPalette );
}

void CIFXWriteManager::WriteQueueX()
{
	IFXDECLARELOCAL(IFXDataBlockX, pBlockX);
	BOOL done = FALSE;

	while (!done)
	{
		m_pPriorityQueue->GetNextBlockX(pBlockX, done);

		if (NULL != pBlockX) {

			m_pBlockWriter->WriteBlockX(*pBlockX);
		}

		IFXRELEASE(pBlockX);
	}
}
