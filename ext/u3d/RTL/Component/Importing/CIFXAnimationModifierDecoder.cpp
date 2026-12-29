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

#include "CIFXAnimationModifierDecoder.h"
#include "IFXCoreCIDs.h"
#include "IFXSceneGraph.h"
#include "IFXPalette.h"
#include "IFXBlockTypes.h"
#include "IFXAnimationModifier.h"
#include "IFXModifierChain.h"
#include "IFXBitStreamX.h"
#include "IFXCheckX.h"

CIFXAnimationModifierDecoder::CIFXAnimationModifierDecoder() :
	IFXDEFINEMEMBER(m_pBonesModifier)
{
	m_uRefCount = 0;
	m_uLoadId = 0;
}

CIFXAnimationModifierDecoder::~CIFXAnimationModifierDecoder()
{
}

U32 CIFXAnimationModifierDecoder::AddRef( void )
{
	return ++m_uRefCount;
}

U32 CIFXAnimationModifierDecoder::Release( void )
{
	if ( 1 == m_uRefCount ) {
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXAnimationModifierDecoder::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		if ( interfaceId == IID_IFXDecoderX)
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

void CIFXAnimationModifierDecoder::InitializeX( const IFXLoadConfig &lc )
{
	if( lc.m_units > 0.0f )
		m_unitScale = lc.m_units;
	IFXModifierBaseDecoder::InitializeX(lc);
}

void CIFXAnimationModifierDecoder::PutNextBlockX( IFXDataBlockX &rDataBlockX )
{
	if(NULL == m_pDataBlockQueueX) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	m_pDataBlockQueueX->AppendBlockX( rDataBlockX );
	if (NULL == m_pObject) {
		U32 uBlockType;
		rDataBlockX.GetBlockTypeX(uBlockType);

		IFXDECLARELOCAL( IFXBitStreamX, pBitStreamX );
		IFXCHECKX(IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pBitStreamX ));
		pBitStreamX->SetDataBlockX( rDataBlockX );

		pBitStreamX->ReadIFXStringX( m_stringObjectName);
		IFXDECLARELOCAL(IFXNameMap, pNameMap);
		m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
		IFXCHECKX(pNameMap->Map(m_uLoadId, m_ePalette, m_stringObjectName));

		pBitStreamX->ReadU32X( m_uChainPosition );

		BOOL bIsKeyframe = FALSE;
		U32 uAttributes = 0;
		U32 isSingleTrack = 0x00000004;
		pBitStreamX->ReadU32X(uAttributes);
		if (uAttributes & isSingleTrack)
			bIsKeyframe = TRUE;

		IFXCHECKX(IFXCreateComponent( CID_IFXAnimationModifier, IID_IFXUnknown, (void**)&m_pObject ));
		IFXDECLARELOCAL(IFXMarker,pMarker );
		IFXCHECKX(m_pObject->QueryInterface( IID_IFXMarker, (void**)&pMarker ));
		IFXDECLARELOCAL(IFXSceneGraph,pSceneGraph);
		IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pSceneGraph ));
		IFXCHECKX(pMarker->SetSceneGraph( pSceneGraph ));
		pMarker->SetExternalFlag(m_bExternal);
		pMarker->SetPriority(rDataBlockX.GetPriorityX(), FALSE, FALSE);

		IFXRELEASE(m_pBonesModifier);
		IFXCHECKX(m_pObject->QueryInterface( IID_IFXAnimationModifier, (void**)&m_pBonesModifier));
		if( bIsKeyframe == TRUE )
			m_pBonesModifier->SetAsKeyframe();
		else
			m_pBonesModifier->SetAsBones();

		ProcessChainX(rDataBlockX);
	}
}

void CIFXAnimationModifierDecoder::TransferX(IFXRESULT &rWarningPartialTransfer)
{

	IFXDECLARELOCAL(IFXSceneGraph,pSceneGraph);
	IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pSceneGraph ));

	IFXDECLARELOCAL(IFXPalette,pNodePalette);
	IFXCHECKX(pSceneGraph->GetPalette( IFXSceneGraph::NODE, &pNodePalette ));

	BOOL bDone = FALSE;
	while (FALSE == bDone) {

		IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
		m_pDataBlockQueueX->GetNextBlockX( pDataBlockX, bDone);

		if(pDataBlockX ) {

			IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
			IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
			pDataBlockX->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
			m_pObject->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
			pObjectMD->AppendX(pBlockMD);

			IFXDECLARELOCAL( IFXBitStreamX, pBitStreamX );
			{
				IFXCHECKX(IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pBitStreamX ));
				pBitStreamX->SetDataBlockX( *pDataBlockX );
			}

			pBitStreamX->ReadIFXStringX( m_stringObjectName);
			IFXDECLARELOCAL(IFXNameMap, pNameMap);
			m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
			IFXCHECKX(pNameMap->Map(m_uLoadId, m_ePalette, m_stringObjectName));

			pBitStreamX->ReadU32X( m_uChainPosition );

			U32 attributes		= 0x00000000;
			U32 isPlaying		= 0x00000001;
			U32 isRootLock		= 0x00000002;

			U32 autoblend		= 0x00000008;

			pBitStreamX->ReadU32X(attributes);

			BOOL bTemp = FALSE ;

			bTemp = (attributes & isPlaying) ? TRUE : FALSE ;
			m_pBonesModifier->Playing() = bTemp;

			bTemp = (attributes & isRootLock) ? TRUE : FALSE ;
			m_pBonesModifier->RootLock() = bTemp;

			bTemp = (attributes & autoblend) ? TRUE : FALSE ;
			m_pBonesModifier->AutoBlend() = bTemp;

			F32 timeScaling = 0.0;
			pBitStreamX->ReadF32X(timeScaling);
			m_pBonesModifier->TimeScale() = timeScaling;

			U32 uMixerCount = 0;
			pBitStreamX->ReadU32X(uMixerCount);

			IFXDECLARELOCAL(IFXPalette,pMixerPalette);
			IFXCHECKX(pSceneGraph->GetPalette( IFXSceneGraph::MIXER, &pMixerPalette ));

			U32 m;
			for (m = 0; m < uMixerCount ; m++) {

				IFXString mixerName;
				pBitStreamX->ReadIFXStringX(mixerName);
				IFXDECLARELOCAL(IFXNameMap, pNameMap);
				m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
				IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::MOTION, mixerName));

				U32 id = 0;

				IFXRESULT iResultFind = pMixerPalette->Find( &mixerName, &id );
				if (IFXFAILURE(iResultFind))	{
					IFXCHECKX(pMixerPalette->Add( &mixerName, &id ));
				}

				U32 attributes = 0x00;
				U32 isLooped = 0x01;
				U32 isSync   = 0x02;
				BOOL bLoop = FALSE;
				BOOL bSync = FALSE;
				pBitStreamX->ReadU32X(attributes);
				if (attributes & isLooped)
					bLoop = TRUE;
				if (attributes & isSync)
					bSync = TRUE;

				F32 fTimeOffset;
				pBitStreamX->ReadF32X(fTimeOffset);

				F32 fTimeScaling;
				pBitStreamX->ReadF32X(fTimeScaling);

				BOOL bDelayMap = TRUE;
				IFXCHECKX(m_pBonesModifier->Queue(mixerName, NULL, NULL, NULL,&fTimeScaling,&bLoop, &bSync,bDelayMap));

			}

			F32 fTemp = 0 ;
			pBitStreamX->ReadF32X(fTemp);
			m_pBonesModifier->BlendTime() = fTemp;
		}
	}

	rWarningPartialTransfer = IFX_OK;
}

IFXRESULT IFXAPI_CALLTYPE CIFXAnimationModifierDecoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		CIFXAnimationModifierDecoder *pComponent = 	new CIFXAnimationModifierDecoder;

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
