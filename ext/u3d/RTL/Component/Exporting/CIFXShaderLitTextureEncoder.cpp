//***************************************************************************
//
//  Copyright (c) 2002 - 2006 Intel Corporation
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
//
//	CIFXShaderLitTextureEncoder.cpp
//
//	DESCRIPTION:
//		Implementation of the CIFXShaderLitTextureEncoder.
//		The CIFXShaderLitTextureEncoder contains CIFXShaderLitTexture encoding
//		functionality that is used by the write manager.
//
//*****************************************************************************

#include "CIFXShaderLitTextureEncoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXCoreCIDs.h"
#include "IFXException.h"
#include "IFXPalette.h"
#include "IFXSceneGraph.h"
#include "IFXShaderLitTexture.h"
#include "IFXMetaDataX.h"
#include "IFXAutoRelease.h"

CIFXShaderLitTextureEncoder::CIFXShaderLitTextureEncoder()
{
	m_bInitialized = FALSE;
	m_pBitStream = NULL;
	m_pCoreServices = NULL;
	m_pNextEncoder = NULL;
	m_pObject = NULL;
	m_uEncoderIndex = 0;
	m_uRefCount = 0;
}

CIFXShaderLitTextureEncoder::~CIFXShaderLitTextureEncoder()
{
	IFXRELEASE( m_pBitStream );
	IFXRELEASE( m_pCoreServices );
	IFXRELEASE( m_pNextEncoder );
	IFXRELEASE( m_pObject );
}

U32 CIFXShaderLitTextureEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXShaderLitTextureEncoder::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXShaderLitTextureEncoder::QueryInterface( IFXREFIID	interfaceId,
													   void**		ppInterface )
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

void CIFXShaderLitTextureEncoder::EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units )
{
	IFXDataBlockX*			pDataBlock = NULL;
	IFXPalette*				pMaterialPalette = NULL;
	IFXSceneGraph*			pSceneGraph = NULL;
	IFXShaderLitTexture*	pShaderLitTexture = NULL;
	IFXPalette*				pTexturePalette = NULL;

	try
	{

		if ( FALSE == m_bInitialized )
			throw IFXException( IFX_E_NOT_INITIALIZED );
		if ( NULL == m_pObject )
			throw IFXException( IFX_E_CANNOT_FIND );

		IFXCHECKX( m_pObject->QueryInterface( IID_IFXShaderLitTexture, (void**)&pShaderLitTexture ) );
		IFXCHECKX( m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pSceneGraph ) );

		m_pBitStream->WriteIFXStringX( rName );

		U32 uFlags = 0;
		if (pShaderLitTexture->GetLightingEnabled()) uFlags |= 0x00000001;
		if (pShaderLitTexture->GetAlphaTestEnabled()) uFlags |= 0x00000002;
		if (pShaderLitTexture->GetRenderMaterial().GetUseVertexColors()) uFlags |= 0x00000004;

		m_pBitStream->WriteU32X( uFlags );

		m_pBitStream->WriteF32X( pShaderLitTexture->GetRenderBlend().GetReference() );

		m_pBitStream->WriteU32X( pShaderLitTexture->GetRenderBlend().GetTestFunc() );

		m_pBitStream->WriteU32X( pShaderLitTexture->GetRenderBlend().GetBlendFunc() );

		m_pBitStream->WriteU32X( pShaderLitTexture->GetRenderPassFlags() );

		U32 uChannels = pShaderLitTexture->GetChannels();
		m_pBitStream->WriteU32X( uChannels );

		U32 uAlphaChannels = pShaderLitTexture->GetAlphaTextureChannels();
		m_pBitStream->WriteU32X( uAlphaChannels );

		IFXString sName;

		IFXCHECKX( pSceneGraph->GetPalette( IFXSceneGraph::MATERIAL, &pMaterialPalette ) );
		IFXCHECKX( pMaterialPalette->GetName( pShaderLitTexture->GetMaterialID(), &sName ) );
		m_pBitStream->WriteIFXStringX( sName );

		IFXCHECKX( pSceneGraph->GetPalette( IFXSceneGraph::TEXTURE, &pTexturePalette) );

		F32 f32Value			= 0.0;
		IFXMatrix4x4* pMatrix	= NULL;

		U32 i;
		for ( i = 0; i < IFX_MAX_TEXUNITS; i++)
		{
			if (uChannels & (1 << i) )
			{

				U32 id = 0;
				IFXCHECKX( pShaderLitTexture->GetTextureID( i, &id ) );
				IFXCHECKX( pTexturePalette->GetName( id, &sName ) );
				m_pBitStream->WriteIFXStringX(sName);

				F32 fIntensity = 1;
				IFXCHECKX( pShaderLitTexture->GetTextureIntensity( i, &fIntensity ) );
				m_pBitStream->WriteF32X( fIntensity );

				IFXShaderLitTexture::BlendFunction blendFunction;

				IFXCHECKX( pShaderLitTexture->GetBlendFunction( i, &blendFunction ) );

				m_pBitStream->WriteU8X((U8)blendFunction);

				IFXShaderLitTexture::BlendSource textureBlendSource;

				IFXCHECKX( pShaderLitTexture->GetBlendSource( i, &textureBlendSource ) );

				m_pBitStream->WriteU8X((U8)textureBlendSource);

				IFXCHECKX( pShaderLitTexture->GetBlendConstant( i, &f32Value ) );

				m_pBitStream->WriteF32X(f32Value);

				IFXShaderLitTexture::TextureMode textureMode;

				IFXCHECKX( pShaderLitTexture->GetTextureMode( i, &textureMode ) );

				m_pBitStream->WriteU8X((U8)textureMode);

				IFXCHECKX( pShaderLitTexture->GetTextureTransform(i, &pMatrix) );

				F32* pElement = pMatrix->Raw();
				U32 ii;
				for ( ii = 0; ii < 16; ii++)
					m_pBitStream->WriteF32X(*pElement++);

				IFXCHECKX( pShaderLitTexture->GetWrapTransform(i, &pMatrix) );

				pElement = pMatrix->Raw();
				for ( ii = 0; ii < 16; ii++)
					m_pBitStream->WriteF32X(*pElement++);

				U8 textureRepeat;
				IFXCHECKX( pShaderLitTexture->GetTextureRepeat( i, &textureRepeat ) );

				m_pBitStream->WriteU8X(textureRepeat);

			}
		}

		m_pBitStream->GetDataBlockX( pDataBlock );

		pDataBlock->SetBlockTypeX( BlockType_ResourceLitTextureShaderU3D );

		pDataBlock->SetPriorityX( 0 );

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
		pDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
		m_pObject->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
		pBlockMD->AppendX(pObjectMD);

		rDataBlockQueue.AppendBlockX( *pDataBlock );

		IFXRELEASE( pDataBlock );
		IFXRELEASE( pMaterialPalette );
		IFXRELEASE( pSceneGraph );
		IFXRELEASE( pShaderLitTexture );
		IFXRELEASE( pTexturePalette );
	}
	catch ( ... )
	{
		IFXRELEASE( pDataBlock );
		IFXRELEASE( pMaterialPalette );
		IFXRELEASE( pSceneGraph );
		IFXRELEASE( pShaderLitTexture );
		IFXRELEASE( pTexturePalette );

		throw;
	}
}

void CIFXShaderLitTextureEncoder::InitializeX( IFXCoreServices& rCoreServices )
{
	try
	{

		IFXRELEASE( m_pCoreServices )
		m_pCoreServices = &rCoreServices;
		m_pCoreServices->AddRef();

		IFXRELEASE( m_pBitStream );
		IFXCHECKX( IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX,
									   (void**)&m_pBitStream ) );

		m_bInitialized = TRUE;
	}
	catch ( ... )
	{
		IFXRELEASE( m_pCoreServices );
		throw;
	}
}

void CIFXShaderLitTextureEncoder::SetObjectX( IFXUnknown& rObject )
{
	try
	{

		IFXRELEASE( m_pObject );
		m_pObject = &rObject;
		m_pObject->AddRef();
	}
	catch ( ... )
	{
		throw;
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXShaderLitTextureEncoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXShaderLitTextureEncoder *pComponent = new CIFXShaderLitTextureEncoder;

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
