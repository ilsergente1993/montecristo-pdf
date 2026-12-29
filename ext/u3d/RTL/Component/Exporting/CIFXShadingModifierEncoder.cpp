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
//	CIFXShadingModifierEncoder.cpp
//
//	DESCRIPTION:
//		Implementation of the CIFXShadingModifierEncoder.
//		The CIFXShadingModifierEncoder contains SDS (surface subdivision) modifier
//		encoding functionality that is used by the write manager.
//
//*****************************************************************************

#include "CIFXShadingModifierEncoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXCoreCIDs.h"
#include "IFXException.h"
#include "IFXShadingModifier.h"
#include "IFXSceneGraph.h"

CIFXShadingModifierEncoder::CIFXShadingModifierEncoder() :
	IFXDEFINEMEMBER(m_pModifier)
{
	m_bInitialized = FALSE;
	m_pBitStream = NULL;
	m_pCoreServices = NULL;
	m_pObject = NULL;
	m_uRefCount = 0;
}

CIFXShadingModifierEncoder::~CIFXShadingModifierEncoder()
{
	IFXRELEASE( m_pBitStream );
	IFXRELEASE( m_pCoreServices );
	IFXRELEASE( m_pObject );
}

U32 CIFXShadingModifierEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXShadingModifierEncoder::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXShadingModifierEncoder::QueryInterface( IFXREFIID interfaceId,
												  void**	ppInterface )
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

void CIFXShadingModifierEncoder::EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units )
{
	IFXShadingModifier*	pShadingModifier = NULL;

	try
	{

		if ( FALSE == m_bInitialized )
			throw IFXException( IFX_E_NOT_INITIALIZED );
		if ( NULL == m_pObject )
			throw IFXException( IFX_E_CANNOT_FIND );

		IFXCHECKX( m_pObject->QueryInterface( IID_IFXShadingModifier,
											  (void**)&pShadingModifier ) );

		m_pBitStream->WriteIFXStringX( rName );

		U32 uTemp = 0;
		IFXCHECKX( m_pModifier->GetModifierChainIndex( uTemp ) );
		m_pBitStream->WriteU32X( uTemp );

		U32 uShadingAttributes = 0;
		U32 uShaderCnt;
		U32 uShaderListCnt;
		IFXDECLARELOCAL( IFXPalette, pShaderPalette );
		IFXDECLARELOCAL( IFXSceneGraph, pSceneGraph );
		U32 uShaderID;

		m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void **)&pSceneGraph );
		IFXASSERT( pSceneGraph );
		pSceneGraph->GetPalette( IFXSceneGraph::SHADER, &pShaderPalette );

		pShadingModifier->GetAttributes( &uShadingAttributes );
		m_pBitStream->WriteU32X( uShadingAttributes );

		pShadingModifier->GetSize( &uShaderListCnt );
		m_pBitStream->WriteU32X( uShaderListCnt );

		U32 i;
		for(  i = 0; i < uShaderListCnt; i++ )
		{
			IFXDECLARELOCAL( IFXShaderList, pShaderList );

			pShadingModifier->GetElementShaderList( i, &pShaderList );
			uShaderCnt = pShaderList->GetNumShaders();
			m_pBitStream->WriteU32X( uShaderCnt );

			U32 j;
			IFXString sShaderName;
			for(  j = 0; j < uShaderCnt; j++ )
			{
				pShaderList->GetShader( j, &uShaderID );
				pShaderPalette->GetName( uShaderID, &sShaderName );
				m_pBitStream->WriteIFXStringX( sShaderName );
			}
		}

		IFXDECLARELOCAL(IFXDataBlockX, pDataBlock);

		m_pBitStream->GetDataBlockX(pDataBlock);

		pDataBlock->SetBlockTypeX(BlockType_ModifierShadingU3D);

		pDataBlock->SetPriorityX(0);

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
		pDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
		m_pModifier->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
		pBlockMD->AppendX(pObjectMD);

		rDataBlockQueue.AppendBlockX(*pDataBlock);

		IFXRELEASE( pShadingModifier );
	}
	catch ( ... )
	{
		IFXRELEASE( pShadingModifier );

		throw;
	}
}

void CIFXShadingModifierEncoder::InitializeX( IFXCoreServices& rCoreServices )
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
		IFXRELEASE( m_pBitStream );

		throw;
	}
}

void CIFXShadingModifierEncoder::SetObjectX( IFXUnknown& rObject )
{
	IFXModifier* pModifier= NULL;

	try
	{

		IFXRELEASE( m_pObject );
		m_pObject = &rObject;
		m_pObject->AddRef();

		m_pObject->QueryInterface( IID_IFXModifier, (void**)&pModifier );

		pModifier->AddRef();
		IFXRELEASE( m_pModifier );
		m_pModifier = pModifier;

		IFXRELEASE( pModifier );
	}
	catch ( ... )
	{
		IFXRELEASE( m_pObject );
		IFXRELEASE( pModifier );

		throw;
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXShadingModifierEncoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXShadingModifierEncoder *pComponent = new CIFXShadingModifierEncoder;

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
