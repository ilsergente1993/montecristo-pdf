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
//
//	CIFXLightNodeEncoder.cpp
//
//	DESCRIPTION:
//		Implementation of the CIFXLightNodeEncoder.
//		The CIFXLightNodeEncoder contains light node encoding functionality
//		that is used by the write manager.
//
//*****************************************************************************

#include "CIFXLightNodeEncoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXException.h"
#include "IFXPalette.h"
#include "IFXLight.h"
#include "IFXMetaDataX.h"
#include "IFXAutoRelease.h"

CIFXLightNodeEncoder::CIFXLightNodeEncoder()
{
	m_bInitialized = FALSE;
	m_uRefCount = 0;
}

CIFXLightNodeEncoder::~CIFXLightNodeEncoder()
{
}

U32 CIFXLightNodeEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXLightNodeEncoder::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXLightNodeEncoder::QueryInterface( IFXREFIID	interfaceId,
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

void CIFXLightNodeEncoder::InitializeX( IFXCoreServices& rCoreServices )
{
	try
	{

		CIFXNodeBaseEncoder::Initialize( rCoreServices );

		if ( TRUE == CIFXNodeBaseEncoder::m_bInitialized )
			CIFXLightNodeEncoder::m_bInitialized = TRUE;
		else
			CIFXLightNodeEncoder::m_bInitialized = FALSE;

		return;
	}

	catch ( ... )
	{
		throw;
	}
}

void CIFXLightNodeEncoder::EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units )
{
	IFXDataBlockX*	pDataBlock = NULL;
	IFXLight*		pLight = NULL;

	try
	{

		if ( FALSE == CIFXLightNodeEncoder::m_bInitialized )
			throw IFXException( IFX_E_NOT_INITIALIZED );

		if ( NULL == m_pNode )
			throw IFXException( IFX_E_CANNOT_FIND );

		CIFXNodeBaseEncoder::CommonNodeEncodeU3D( rName, units );

		m_pNode->QueryInterface( IID_IFXLight, (void**)&pLight );

		IFXString sName;

		U32 uLightResourceIndex = 0;
		pLight->GetLightResourceID( &uLightResourceIndex );
		IFXDECLARELOCAL( IFXPalette, pLightResourcePalette );

		IFXCHECKX( m_pSceneGraph->GetPalette( IFXSceneGraph::LIGHT, &pLightResourcePalette ) );

		if ( uLightResourceIndex != (U32)(-1) )
		{
			IFXCHECKX( pLightResourcePalette->GetName( uLightResourceIndex,
													   &sName) );
		}
		else
		{
			IFXCHECKX( sName.Assign(L"") );
		}

		m_pBitStream->WriteIFXStringX( sName );

		m_pBitStream->GetDataBlockX( pDataBlock );

		pDataBlock->SetBlockTypeX( BlockType_NodeLightU3D );

		pDataBlock->SetPriorityX( 0 );

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
		pDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
		m_pNode->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
		pBlockMD->AppendX(pObjectMD);

		rDataBlockQueue.AppendBlockX( *pDataBlock );

		IFXRELEASE( pDataBlock );
		IFXRELEASE( pLight );

		return;
	}

	catch ( ... )
	{

		IFXRELEASE( pDataBlock );
		IFXRELEASE( pLight );

		throw;
	}
}

void CIFXLightNodeEncoder::SetObjectX( IFXUnknown& rObject )
{
	IFXNode* pNode = NULL;

	try
	{

		IFXCHECKX( rObject.QueryInterface( IID_IFXNode, (void**)&pNode ) );

		if ( NULL == pNode )
			throw IFXException( IFX_E_INVALID_POINTER );

		CIFXNodeBaseEncoder::SetNode( *pNode );

		IFXRELEASE( pNode );

		return;
	}

	catch ( ... )
	{
		IFXRELEASE( pNode );

		throw;
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXLightNodeEncoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXLightNodeEncoder *pComponent = new CIFXLightNodeEncoder;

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
