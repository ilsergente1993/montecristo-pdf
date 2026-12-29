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
//  CIFXSubdivisionModifierEncoder.cpp
//
//  DESCRIPTION:
//    Implementation of the CIFXSubdivisionModifierEncoder.
//    The CIFXSubdivisionModifierEncoder contains SDS (surface subdivision) modifier
//    encoding functionality that is used by the write manager.
//
//*****************************************************************************

#include "CIFXSubdivisionModifierEncoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXCoreCIDs.h"
#include "IFXException.h"
#include "IFXSubdivModifier.h"

CIFXSubdivisionModifierEncoder::CIFXSubdivisionModifierEncoder() :
IFXDEFINEMEMBER(m_pModifier)
{
	m_bInitialized = FALSE;
	m_pBitStream = NULL;
	m_pCoreServices = NULL;
	m_pObject = NULL;
	m_uRefCount = 0;
}

CIFXSubdivisionModifierEncoder::~CIFXSubdivisionModifierEncoder()
{
	IFXRELEASE( m_pBitStream );
	IFXRELEASE( m_pCoreServices );
	IFXRELEASE( m_pObject );
}

U32 CIFXSubdivisionModifierEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXSubdivisionModifierEncoder::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXSubdivisionModifierEncoder::QueryInterface( IFXREFIID interfaceId,
														 void**  ppInterface )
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

void CIFXSubdivisionModifierEncoder::EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units )
{
	IFXSubdivModifier* pSubdivisionModifier = NULL;

	F32  fTemp = 0.0f;
	BOOL bTemp = FALSE;

	try
	{

		if ( FALSE == m_bInitialized )
			throw IFXException( IFX_E_NOT_INITIALIZED );
		if ( NULL == m_pObject )
			throw IFXException( IFX_E_CANNOT_FIND );

		IFXCHECKX( m_pObject->QueryInterface( IID_IFXSubdivModifier,
			(void**)&pSubdivisionModifier ) );

		m_pBitStream->WriteIFXStringX( rName );

		U32 uTemp = 0;
		IFXCHECKX( m_pModifier->GetModifierChainIndex( uTemp ) );
		m_pBitStream->WriteU32X( uTemp );

		U32 uFlags = 0;
		IFXCHECKX( pSubdivisionModifier->GetEnable( &bTemp ) );
		if (bTemp) uFlags |= 0x00000001;
		IFXCHECKX( pSubdivisionModifier->GetAdaptive( &bTemp ) );
		if (bTemp) uFlags |= 0x00000002;
		m_pBitStream->WriteU32X( uFlags );

		IFXCHECKX( pSubdivisionModifier->GetDepth( &uTemp ) );
		m_pBitStream->WriteU32X( uTemp );

		IFXCHECKX( pSubdivisionModifier->GetTension( &fTemp ) );
		m_pBitStream->WriteF32X( fTemp );

		IFXCHECKX( pSubdivisionModifier->GetError( &fTemp ) );
		m_pBitStream->WriteF32X( fTemp );

		IFXDECLARELOCAL(IFXDataBlockX, pDataBlock);

		m_pBitStream->GetDataBlockX(pDataBlock);

		pDataBlock->SetBlockTypeX(BlockType_ModifierSubdivisionU3D);

		pDataBlock->SetPriorityX(0);

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
		pDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
		m_pModifier->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
		pBlockMD->AppendX(pObjectMD);

		rDataBlockQueue.AppendBlockX(*pDataBlock);

		IFXRELEASE( pSubdivisionModifier );
	}

	catch ( ... )
	{
		IFXRELEASE( pSubdivisionModifier );

		throw;
	}
}

void CIFXSubdivisionModifierEncoder::InitializeX( IFXCoreServices& rCoreServices )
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

void CIFXSubdivisionModifierEncoder::SetObjectX( IFXUnknown& rObject )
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

IFXRESULT IFXAPI_CALLTYPE CIFXSubdivisionModifierEncoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXSubdivisionModifierEncoder *pComponent = new CIFXSubdivisionModifierEncoder;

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
