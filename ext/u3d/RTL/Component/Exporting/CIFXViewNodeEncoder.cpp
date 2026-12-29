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

#include "CIFXViewNodeEncoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXException.h"
#include "IFXPalette.h"
#include "IFXView.h"
#include "IFXMetaDataX.h"
#include "IFXAutoRelease.h"

CIFXViewNodeEncoder::CIFXViewNodeEncoder()
{
	m_bInitialized = FALSE;
	m_uRefCount = 0;
}

CIFXViewNodeEncoder::~CIFXViewNodeEncoder()
{
}

U32 CIFXViewNodeEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXViewNodeEncoder::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXViewNodeEncoder::QueryInterface( IFXREFIID  interfaceId,
											  void**   ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXEncoderX )
		{
			*ppInterface = ( IFXEncoderX* ) this;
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
		rc = IFX_E_INVALID_POINTER;

	IFXRETURN(rc);
}

void CIFXViewNodeEncoder::EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units )
{
	IFXDataBlockX*  pDataBlock = NULL;
	IFXPalette*     pTexPalette = NULL;
	IFXView*    pView = NULL;
	U32       attributes = 0;

	try
	{

		if ( FALSE == CIFXViewNodeEncoder::m_bInitialized )
			throw IFXException( IFX_E_NOT_INITIALIZED );

		if( units <= 0.0f )
			throw IFXException( IFX_E_INVALID_RANGE );

		IFXCHECKX(m_pSceneGraph->GetPalette( IFXSceneGraph::TEXTURE, &pTexPalette ));

		if ( NULL == m_pNode )
			throw IFXException( IFX_E_CANNOT_FIND );

		CIFXNodeBaseEncoder::CommonNodeEncodeU3D( rName, units );

		IFXCHECKX( m_pNode->QueryInterface( IID_IFXView, (void**)&pView ) );

		if ( NULL == pView )
			throw IFXException( IFX_E_UNSUPPORTED );

		IFXString sName;

		U32 uViewResourceIndex = 0;
		pView->GetViewResourceID( &uViewResourceIndex );
		IFXDECLARELOCAL( IFXPalette, pViewResourcePalette );

		IFXCHECKX( m_pSceneGraph->GetPalette( IFXSceneGraph::VIEW, &pViewResourcePalette ) );

		if ( uViewResourceIndex != (U32)(-1) )
		{
			IFXCHECKX( pViewResourcePalette->GetName( uViewResourceIndex,
				&sName) );
		}
		else
		{
			IFXCHECKX( sName.Assign(L"") );
		}

		m_pBitStream->WriteIFXStringX( sName );

		attributes = pView->GetAttributes();
		m_pBitStream->WriteU32X( attributes );

		m_pBitStream->WriteF32X(pView->GetNearClip()/(F32)units);

		F32 fTemp = pView->GetFarClip();
		if( FLT_MAX * (F32)units < fTemp )
			fTemp = FLT_MAX * (F32)units;
		m_pBitStream->WriteF32X(fTemp/(F32)units);

		const U32 attributesMasked = attributes & ~IFX_PERCENTDIMEN;

		if( IFX_PERSPECTIVE3 == attributesMasked )
		{
			IFXCHECKX(pView->GetProjection(&fTemp));
			m_pBitStream->WriteF32X(fTemp);
		}
		else if ( IFX_ORTHOGRAPHIC == attributesMasked )
		{
			IFXCHECKX(pView->GetOrthoHeight(&fTemp));
			m_pBitStream->WriteF32X(fTemp);
		}
		else if( IFX_PERSPECTIVE2 == attributesMasked )
		{
			IFXCHECKX(pView->GetProjection(&fTemp));

			m_pBitStream->WriteF32X(fTemp);
			m_pBitStream->WriteF32X(fTemp);
			m_pBitStream->WriteF32X(fTemp);
		}
		else if( IFX_PERSPECTIVE1 == attributesMasked )
		{
			IFXCHECKX(pView->GetProjection(&fTemp));

			m_pBitStream->WriteF32X(fTemp);
			m_pBitStream->WriteF32X(fTemp);
			m_pBitStream->WriteF32X(fTemp);
		}

		IFXF32Rect rcViewport;
		IFXCHECKX(pView->GetViewport(rcViewport));

		m_pBitStream->WriteF32X(rcViewport.m_Width);
		m_pBitStream->WriteF32X(rcViewport.m_Height);

		m_pBitStream->WriteF32X(rcViewport.m_X);
		m_pBitStream->WriteF32X(rcViewport.m_Y);

		U32 uNumLayers = 0;

		IFXCHECKX(pView->GetLayerCount(IFX_VIEW_BACKDROP, uNumLayers));
		m_pBitStream->WriteU32X(uNumLayers);

		U32 i;
		for(i = 0; i < uNumLayers; i++)
		{
			IFXString tempString;

			IFXViewLayer layer;
			IFXCHECKX(pView->GetLayer(IFX_VIEW_BACKDROP, i, layer));

			IFXCHECKX( pTexPalette->GetName( layer.m_uTextureId, &tempString ) );
			m_pBitStream->WriteIFXStringX(tempString);

			m_pBitStream->WriteF32X(layer.m_fBlend);

			m_pBitStream->WriteF32X(layer.m_fRotation);

			m_pBitStream->WriteF32X((F32)layer.m_iLocX);
			m_pBitStream->WriteF32X((F32)layer.m_iLocY);

			m_pBitStream->WriteI32X(layer.m_iRegX);
			m_pBitStream->WriteI32X(layer.m_iRegY);

			m_pBitStream->WriteF32X(layer.m_vScale.X());
			m_pBitStream->WriteF32X(layer.m_vScale.Y());
		}

		IFXCHECKX(pView->GetLayerCount(IFX_VIEW_OVERLAY, uNumLayers));
		m_pBitStream->WriteU32X(uNumLayers);

		for(i = 0; i < uNumLayers; i++)
		{
			IFXString tempString;

			IFXViewLayer layer;
			IFXCHECKX(pView->GetLayer(IFX_VIEW_OVERLAY, i, layer));

			IFXCHECKX( pTexPalette->GetName( layer.m_uTextureId, &tempString ) );
			m_pBitStream->WriteIFXStringX(tempString);

			m_pBitStream->WriteF32X(layer.m_fBlend);

			m_pBitStream->WriteF32X(layer.m_fRotation);

			m_pBitStream->WriteF32X((F32)layer.m_iLocX);
			m_pBitStream->WriteF32X((F32)layer.m_iLocY);

			m_pBitStream->WriteI32X(layer.m_iRegX);
			m_pBitStream->WriteI32X(layer.m_iRegY);

			m_pBitStream->WriteF32X(layer.m_vScale.X());
			m_pBitStream->WriteF32X(layer.m_vScale.Y());
		}

		m_pBitStream->GetDataBlockX( pDataBlock );

		pDataBlock->SetBlockTypeX( BlockType_NodeViewU3D );

		pDataBlock->SetPriorityX(0);

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
		pDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
		m_pNode->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
		pBlockMD->AppendX(pObjectMD);

		rDataBlockQueue.AppendBlockX( *pDataBlock );

		IFXRELEASE( pTexPalette );
		IFXRELEASE( pDataBlock );
		IFXRELEASE( pView );
	}
	catch ( ... )
	{

		IFXRELEASE( pDataBlock );
		IFXRELEASE( pTexPalette );
		IFXRELEASE( pView );

		throw;
	}
}

void CIFXViewNodeEncoder::InitializeX( IFXCoreServices& rCoreServices )
{
	try
	{

		CIFXNodeBaseEncoder::Initialize( rCoreServices );

		if ( TRUE == CIFXNodeBaseEncoder::m_bInitialized )
			CIFXViewNodeEncoder::m_bInitialized = TRUE;
		else
			CIFXViewNodeEncoder::m_bInitialized = FALSE;
	}
	catch ( ... )
	{
		throw;
	}
}

void CIFXViewNodeEncoder::SetObjectX( IFXUnknown& rObject )
{
	IFXNode* pNode = NULL;

	try
	{

		IFXCHECKX( rObject.QueryInterface( IID_IFXNode, (void**)&pNode ) );

		if ( NULL == pNode )
			throw IFXException( IFX_E_UNSUPPORTED );

		CIFXNodeBaseEncoder::SetNode( *pNode );

		IFXRELEASE( pNode );
	}
	catch ( ... )
	{
		IFXRELEASE( pNode );

		throw;
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXViewNodeEncoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXViewNodeEncoder *pComponent = new CIFXViewNodeEncoder;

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

	IFXRETURN( rc );
}
