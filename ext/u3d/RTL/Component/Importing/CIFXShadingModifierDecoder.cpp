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

#include "IFXCoreCIDs.h"
#include "IFXShadingModifier.h"
#include "CIFXShadingModifierDecoder.h"
#include "IFXCheckX.h"
#include "IFXBitStreamX.h"

CIFXShadingModifierDecoder::CIFXShadingModifierDecoder()
{
}

CIFXShadingModifierDecoder::~CIFXShadingModifierDecoder()
{
}

U32 CIFXShadingModifierDecoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXShadingModifierDecoder::Release()
{
	if ( 1 == m_uRefCount ) {
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXShadingModifierDecoder::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		if ( interfaceId == IID_IFXDecoderX )
		{
			*ppInterface = ( IFXDecoderX* ) this;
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
	} else {
		rc = IFX_E_INVALID_POINTER;
	}

	return rc;
}

void CIFXShadingModifierDecoder::InitializeX(const IFXLoadConfig &lc)
{
	IFXModifierBaseDecoder::InitializeX(lc);
}

void CIFXShadingModifierDecoder::PutNextBlockX( IFXDataBlockX &rDataBlockX )
{
	if(NULL == m_pDataBlockQueueX) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	m_pDataBlockQueueX->AppendBlockX( rDataBlockX );
	CreateObjectX(rDataBlockX, CID_IFXShadingModifier);
}

void CIFXShadingModifierDecoder::TransferX(IFXRESULT &rWarningPartialTransfer)
{
	if(NULL == m_pCoreServices || NULL == m_pObject) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	BOOL bDone = FALSE;
	while ( IFX_OK == bDone) {

		IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
		m_pDataBlockQueueX->GetNextBlockX( pDataBlockX, bDone);

		if(pDataBlockX) {

			ProcessShadingModifierBlockX(*pDataBlockX);
		}
	}

	rWarningPartialTransfer = IFX_OK;
}

void CIFXShadingModifierDecoder::ProcessShadingModifierBlockX( IFXDataBlockX &rDataBlockX )
{

	IFXDECLARELOCAL(IFXShadingModifier,pShadingModifier);
	IFXCHECKX(m_pObject->QueryInterface( IID_IFXShadingModifier, (void**)&pShadingModifier ));

	IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
	IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
	rDataBlockX.QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
	m_pObject->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
	pObjectMD->AppendX(pBlockMD);

	IFXDECLARELOCAL( IFXBitStreamX, pBitStreamX );
	{
		IFXCHECKX(IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pBitStreamX ));
		pBitStreamX->SetDataBlockX( rDataBlockX );
	}

	pBitStreamX->ReadIFXStringX( m_stringObjectName);
	IFXDECLARELOCAL(IFXNameMap, pNameMap);
	m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
	IFXCHECKX(pNameMap->Map(m_uLoadId, m_ePalette, m_stringObjectName));

	pBitStreamX->ReadU32X( m_uChainPosition );

	U32 uShadingAttributes;
	U32 uShaderCnt;
	U32 uShaderListCnt;
	IFXString sShaderName;
	IFXDECLARELOCAL( IFXPalette, pShaderPalette );
	IFXDECLARELOCAL( IFXSceneGraph, pSceneGraph );
	U32 uShaderID;

	IFXCHECKX( m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void **)&pSceneGraph ) );
	IFXCHECKX( pSceneGraph->GetPalette( IFXSceneGraph::SHADER, &pShaderPalette ) );

	pBitStreamX->ReadU32X( uShadingAttributes );
	IFXCHECKX( pShadingModifier->SetAttributes( uShadingAttributes ) );

	pBitStreamX->ReadU32X( uShaderListCnt );

	U32 uBlockSize = 0;
	rDataBlockX.GetSizeX( uBlockSize );
	if ( uShaderListCnt > uBlockSize / 4 )
		IFXCHECKX( IFX_E_INVALID_FILE );

	U32 i;
	for(  i = 0; i < uShaderListCnt; i++ )
	{
		IFXDECLARELOCAL( IFXShaderList, pShaderList );
		IFXCHECKX( IFXCreateComponent(CID_IFXShaderList, IID_IFXShaderList, (void**)&pShaderList) );

		pBitStreamX->ReadU32X( uShaderCnt );
		if ( uShaderCnt > uBlockSize / 2 )
			IFXCHECKX( IFX_E_INVALID_FILE );
		IFXCHECKX( pShaderList->Allocate( uShaderCnt ) );

		U32 j;
		for(  j = 0; j < uShaderCnt; j++ )
		{

			pBitStreamX->ReadIFXStringX( sShaderName );
			IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::SHADER, sShaderName));
			IFXRESULT rc = pShaderPalette->Find( sShaderName, &uShaderID );

			if (IFXFAILURE(rc))
			{
				IFXUnknown* pUnk = NULL;

				rc = pShaderPalette->Add( &sShaderName, &uShaderID );
				if (IFXSUCCESS(rc)) {
					IFXCHECKX( IFXCreateComponent( CID_IFXShaderLitTexture, IID_IFXUnknown, (void**)&pUnk) );
					IFXDECLARELOCAL( IFXMarker, pMarker );
					IFXCHECKX(pUnk->QueryInterface( IID_IFXMarker, (void**)&pMarker ));
					IFXDECLARELOCAL( IFXSceneGraph, pSceneGraph );
					IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pSceneGraph ));
					IFXCHECKX(pMarker->SetSceneGraph( pSceneGraph ));
					IFXCHECKX( pShaderPalette->SetResourcePtr( uShaderID, pUnk ) );
					pMarker->SetExternalFlag(m_bExternal);
					pMarker->SetPriority(rDataBlockX.GetPriorityX(), FALSE, FALSE);
				}
				IFXRELEASE(pUnk);
			}

			IFXCHECKX( pShaderList->SetShader( j, uShaderID ) );
		}

		IFXCHECKX( pShadingModifier->SetElementShaderList( i, pShaderList ) );
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXShadingModifierDecoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		CIFXShadingModifierDecoder *pComponent = new CIFXShadingModifierDecoder;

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
