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
#include "IFXBlockTypes.h"
#include "IFXView.h"
#include "CIFXViewDecoder.h"
#include "IFXCheckX.h"

CIFXViewDecoder::CIFXViewDecoder()
{
	m_units = 1.0f;
}

CIFXViewDecoder::~CIFXViewDecoder()
{
}

U32 CIFXViewDecoder::AddRef( void )
{
	return ++m_uRefCount;
}

U32 CIFXViewDecoder::Release( void )
{
	if ( 1 == m_uRefCount ) {
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXViewDecoder::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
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

void CIFXViewDecoder::LoadViewNodeBlockU3DX(IFXDataBlockX &rDataBlockX)
{
	U32   attributes = 0 ;
	F32   fTemp   = 0.0 ;
	U32 i;

	{

		if (CommonNodeReadU3DX(rDataBlockX) == FALSE) return;

		if( m_unitScale > 0.0f && m_unitScale != 1.0f )
		{
			IFXMatrix4x4 matrix;

			for( i = 0; i < m_pNode->GetNumberOfParents(); ++i )
			{
				matrix = m_pNode->GetMatrix(i);

				matrix[12] *= (F32)m_unitScale;
				matrix[13] *= (F32)m_unitScale;
				matrix[14] *= (F32)m_unitScale;

				IFXCHECKX(m_pNode->SetMatrix(i, &matrix));
			}
		}

		IFXDECLARELOCAL(IFXView,pViewNode);
		IFXCHECKX(m_pNode->QueryInterface(IID_IFXView,(void**)&pViewNode));

		IFXDECLARELOCAL(IFXPalette,pTexPalette);
		IFXCHECKX(m_pSceneGraph->GetPalette( IFXSceneGraph::TEXTURE, &pTexPalette ));

		IFXString sResName;
		m_pBitStreamX->ReadIFXStringX( sResName );

		IFXDECLARELOCAL(IFXNameMap, pNameMap);
		m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
		IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::VIEW, sResName));

		m_pBitStreamX->ReadU32X( attributes );
		pViewNode->SetAttributes( attributes );

		m_pBitStreamX->ReadF32X( fTemp );
		IFXCHECKX(pViewNode->SetNearClip( fTemp*(F32)m_units ));

		m_pBitStreamX->ReadF32X( fTemp );
		if( FLT_MAX / (F32)m_units < fTemp )
			fTemp = FLT_MAX / (F32)m_units;
		IFXCHECKX(pViewNode->SetFarClip( fTemp*(F32)m_units ));

		const U32 attributesMasked = attributes & ~IFX_PERCENTDIMEN;

		m_pBitStreamX->ReadF32X( fTemp );

		if( IFX_PERSPECTIVE3 == attributesMasked )
		{
			pViewNode->SetProjection( fTemp );
		}
		else if ( IFX_ORTHOGRAPHIC == attributesMasked )
		{
			pViewNode->SetOrthoHeight( fTemp );
		}
		else if( IFX_PERSPECTIVE2 == attributesMasked )
		{

			m_pBitStreamX->ReadF32X( fTemp );
			m_pBitStreamX->ReadF32X( fTemp );
			pViewNode->SetProjection( fTemp );
		}
		else if( IFX_PERSPECTIVE1 == attributesMasked )
		{

			m_pBitStreamX->ReadF32X( fTemp );
			m_pBitStreamX->ReadF32X( fTemp );
			pViewNode->SetProjection( fTemp );
		}

		{
			IFXF32Rect rcView;

			m_pBitStreamX->ReadF32X( rcView.m_Width );
			m_pBitStreamX->ReadF32X( rcView.m_Height );

			m_pBitStreamX->ReadF32X( rcView.m_X );
			m_pBitStreamX->ReadF32X( rcView.m_Y );

			IFXCHECKX(pViewNode->SetViewport( rcView ));
		}

		U32 uNumChannels = 0;
		m_pBitStreamX->ReadU32X( uNumChannels );

		for(i = 0; i < uNumChannels; i++)
		{
			IFXViewLayer layer;
			IFXString sTexName;
			I32 iTemp = 0;

			m_pBitStreamX->ReadIFXStringX( sTexName );
			IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::TEXTURE, sTexName));

			IFXRESULT iFindResult = pTexPalette->Find(&sTexName, &layer.m_uTextureId);
			if (IFXFAILURE(iFindResult))
			{

				IFXCHECKX(pTexPalette->Add(&sTexName, &layer.m_uTextureId));
			}

			m_pBitStreamX->ReadF32X( fTemp );
			layer.m_fBlend = fTemp;

			m_pBitStreamX->ReadF32X( fTemp );
			layer.m_fRotation = fTemp;

			m_pBitStreamX->ReadF32X( fTemp );
			layer.m_iLocX = fTemp;

			m_pBitStreamX->ReadF32X( fTemp );
			layer.m_iLocY = fTemp;

			m_pBitStreamX->ReadI32X( iTemp );
			layer.m_iRegX = iTemp;

			m_pBitStreamX->ReadI32X( iTemp );
			layer.m_iRegY = iTemp;

			m_pBitStreamX->ReadF32X( layer.m_vScale.X() );
			m_pBitStreamX->ReadF32X( layer.m_vScale.Y() );

			IFXRect viewport;
			viewport.Set(0,0,1,1);
			IFXCHECKX(pViewNode->AddLayer(IFX_VIEW_BACKDROP, layer, &viewport, 1, 1 ));
		}

		uNumChannels = 0;
		m_pBitStreamX->ReadU32X( uNumChannels );

		for(i = 0; i < uNumChannels; i++)
		{
			IFXViewLayer layer;
			IFXString sTexName;
			I32 iTemp = 0;

			m_pBitStreamX->ReadIFXStringX( sTexName );
			IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::TEXTURE, sTexName));

			IFXRESULT iFindResult = pTexPalette->Find(&sTexName, &layer.m_uTextureId);
			if (IFXFAILURE(iFindResult))
			{

				IFXCHECKX(pTexPalette->Add(&sTexName, &layer.m_uTextureId));
			}

			m_pBitStreamX->ReadF32X( fTemp );
			layer.m_fBlend = fTemp;

			m_pBitStreamX->ReadF32X( fTemp );
			layer.m_fRotation = fTemp;

			m_pBitStreamX->ReadF32X( fTemp );
			layer.m_iLocX = fTemp;

			m_pBitStreamX->ReadF32X( fTemp );
			layer.m_iLocY = fTemp;

			m_pBitStreamX->ReadI32X( iTemp );
			layer.m_iRegX = iTemp;

			m_pBitStreamX->ReadI32X( iTemp );
			layer.m_iRegY = iTemp;

			m_pBitStreamX->ReadF32X( layer.m_vScale.X() );
			m_pBitStreamX->ReadF32X( layer.m_vScale.Y() );

			IFXRect viewport;
			viewport.Set(0,0,1,1);
			IFXCHECKX(pViewNode->AddLayer(IFX_VIEW_OVERLAY, layer, &viewport, 1, 1 ));
		}

		IFXDECLARELOCAL( IFXPalette, pViewResourcePalette );
		IFXDECLARELOCAL( IFXSceneGraph, pSceneGraph );
		IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pSceneGraph ));
		IFXCHECKX(pSceneGraph->GetPalette( IFXSceneGraph::VIEW, &pViewResourcePalette ));

		U32 uViewResourceId = 0;

		IFXRESULT rc = pViewResourcePalette->Find( &sResName, &uViewResourceId );

		if (IFXFAILURE(rc))
		{
			IFXViewResource* pViewResource = NULL;

			rc = pViewResourcePalette->Add( &sResName, &uViewResourceId );

			if (IFXSUCCESS(rc))
			{
				IFXCHECKX( IFXCreateComponent( CID_IFXViewResource, IID_IFXViewResource, (void**)&pViewResource ) );
				IFXDECLARELOCAL( IFXUnknown, pUnk );
				IFXCHECKX( pViewResource->QueryInterface( IID_IFXUnknown, (void**)&pUnk ) );

				IFXDECLARELOCAL( IFXMarker, pMarker );
				IFXCHECKX(pUnk->QueryInterface( IID_IFXMarker, (void**)&pMarker ));
				IFXDECLARELOCAL( IFXSceneGraph, pSceneGraph );
				IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pSceneGraph ));
				IFXCHECKX(pMarker->SetSceneGraph( pSceneGraph ));
				pMarker->SetExternalFlag(m_bExternal);
				pMarker->SetPriority(rDataBlockX.GetPriorityX(), FALSE, FALSE);

				IFXCHECKX( pViewResourcePalette->SetResourcePtr( uViewResourceId, pUnk ) );
				IFXRELEASE(pUnk);
			}
			IFXRELEASE(pViewResource);
		}

		IFXDECLARELOCAL( IFXView, pView );
		IFXCHECKX( m_pNode->QueryInterface(IID_IFXView,(void**)&pView) );
		IFXCHECKX( pView->SetViewResourceID(uViewResourceId) );
		IFXRELEASE(pView);
	}
}

void CIFXViewDecoder::InitializeX(const IFXLoadConfig &lc)
{
	if( lc.m_units > 0.0f )
		m_units = lc.m_units;
	CIFXNodeBaseDecoder::InitializeX(lc);
}

void CIFXViewDecoder::PutNextBlockX( IFXDataBlockX &rDataBlockX )
{
	if(NULL == m_pDataBlockQueueX) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	m_pDataBlockQueueX->AppendBlockX( rDataBlockX );
	CreateObjectX(rDataBlockX, CID_IFXView);
}

void CIFXViewDecoder::TransferX(IFXRESULT &rWarningPartialTransfer)
{
	CheckInitializedX();

	BOOL bDone = FALSE;
	while (FALSE == bDone) {

		IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
		m_pDataBlockQueueX->GetNextBlockX( pDataBlockX, bDone);

		if(pDataBlockX) {

			LoadViewNodeBlockU3DX( *pDataBlockX );
		}
	}

	rWarningPartialTransfer = IFX_OK;
}

IFXRESULT IFXAPI_CALLTYPE CIFXViewDecoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {

		CIFXViewDecoder *pComponent = new CIFXViewDecoder;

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

	return rc;
}
