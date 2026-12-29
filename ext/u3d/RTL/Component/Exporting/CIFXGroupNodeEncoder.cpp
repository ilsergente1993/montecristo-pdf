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
//	CIFXGroupNodeEncoder.cpp
//
//	DESCRIPTION:
//		Implementation of the CIFXGroupNodeEncoder.
//		The CIFXGroupNodeEncoder contains group node encoding functionality
//		that is used by the write manager.
//
//*****************************************************************************

#include "CIFXGroupNodeEncoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXException.h"
#include "IFXMetaDataX.h"
#include "IFXAutoRelease.h"

CIFXGroupNodeEncoder::CIFXGroupNodeEncoder()
{
	m_bInitialized = FALSE;
	m_uRefCount = 0;
}

CIFXGroupNodeEncoder::~CIFXGroupNodeEncoder()
{
}

U32 CIFXGroupNodeEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXGroupNodeEncoder::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXGroupNodeEncoder::QueryInterface( IFXREFIID	interfaceId,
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

void CIFXGroupNodeEncoder::EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units )
{
	IFXDataBlockX*	pDataBlock = NULL;

	try
	{

		if ( FALSE == CIFXGroupNodeEncoder::m_bInitialized )
			throw IFXException( IFX_E_NOT_INITIALIZED );

		CIFXNodeBaseEncoder::CommonNodeEncodeU3D( rName, units );

		m_pBitStream->GetDataBlockX( pDataBlock );

		pDataBlock->SetBlockTypeX( BlockType_NodeGroupU3D );

		pDataBlock->SetPriorityX( 0 );

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
		pDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
		m_pNode->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
		pBlockMD->AppendX(pObjectMD);

		rDataBlockQueue.AppendBlockX( *pDataBlock );

		IFXRELEASE( pDataBlock );
	}
	catch ( ... )
	{
		IFXRELEASE( pDataBlock );

		throw;
	}
}

void CIFXGroupNodeEncoder::InitializeX( IFXCoreServices& rCoreServices )
{
	try
	{

		CIFXNodeBaseEncoder::Initialize( rCoreServices );

		if ( TRUE == CIFXNodeBaseEncoder::m_bInitialized )
			CIFXGroupNodeEncoder::m_bInitialized = TRUE;
		else
			CIFXGroupNodeEncoder::m_bInitialized = FALSE;
	}
	catch ( ... )
	{
		throw;
	}
}

void CIFXGroupNodeEncoder::SetObjectX( IFXUnknown& rObject )
{
	IFXNode* pNode = NULL;

	try
	{

		IFXCHECKX( rObject.QueryInterface( IID_IFXNode, (void**)&pNode ) );

		if ( NULL == pNode )
			throw IFXException( IFX_E_INVALID_POINTER );

		CIFXNodeBaseEncoder::SetNode( *pNode );

		IFXRELEASE( pNode );
	}
	catch ( ... )
	{
		IFXRELEASE( pNode );

		throw;
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXGroupNodeEncoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXGroupNodeEncoder *pComponent = new CIFXGroupNodeEncoder;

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
