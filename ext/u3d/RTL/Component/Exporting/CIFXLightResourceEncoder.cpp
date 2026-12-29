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
//	CIFXLightResourceEncoder.cpp
//
//	DESCRIPTION:
//		Implementation of the CIFXLightResourceEncoder.
//		The CIFXLightResourceEncoder contains light node encoding functionality
//		that is used by the write manager.
//
//*****************************************************************************

#include "CIFXLightResourceEncoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXException.h"
#include "IFXPalette.h"
#include "IFXLight.h"
#include "IFXMetaDataX.h"
#include "IFXAutoRelease.h"
#include "IFXRenderContext.h"

CIFXLightResourceEncoder::CIFXLightResourceEncoder()
{
	m_pLightRes = NULL;
	m_bInitialized = FALSE;
	m_uRefCount = 0;
}

CIFXLightResourceEncoder::~CIFXLightResourceEncoder()
{
	IFXRELEASE( m_pLightRes );
}

U32 CIFXLightResourceEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXLightResourceEncoder::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXLightResourceEncoder::QueryInterface( IFXREFIID	interfaceId,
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

void CIFXLightResourceEncoder::InitializeX( IFXCoreServices& rCoreServices )
{
	try
	{

		CIFXNodeBaseEncoder::Initialize( rCoreServices );

		if ( TRUE == CIFXNodeBaseEncoder::m_bInitialized )
			CIFXLightResourceEncoder::m_bInitialized = TRUE;
		else
			CIFXLightResourceEncoder::m_bInitialized = FALSE;

		return;
	}

	catch ( ... )
	{
		throw;
	}
}

void CIFXLightResourceEncoder::EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units )
{
	IFXDataBlockX* pDataBlock = NULL;

	try
	{

		if ( FALSE == CIFXLightResourceEncoder::m_bInitialized )
			throw IFXException( IFX_E_NOT_INITIALIZED );

		if ( NULL == m_pLightRes )
			throw IFXException( IFX_E_CANNOT_FIND );

		m_pBitStream->WriteIFXStringX(rName);

		m_pBitStream->WriteU32X((U32)m_pLightRes->GetAttributes());

		m_pBitStream->WriteU8X((U8)m_pLightRes->GetType());

		IFXVector4 vColor = m_pLightRes->GetColor();
		m_pBitStream->WriteF32X(vColor.R());
		m_pBitStream->WriteF32X(vColor.G());
		m_pBitStream->WriteF32X(vColor.B());
		m_pBitStream->WriteF32X(vColor.A());

		F32 fAttenuation[3];
		IFXCHECKX( m_pLightRes->GetAttenuation(fAttenuation) );
		m_pBitStream->WriteF32X(fAttenuation[IFXLightResource::CONSTANT]);
		m_pBitStream->WriteF32X(fAttenuation[IFXLightResource::LINEAR]);
		m_pBitStream->WriteF32X(fAttenuation[IFXLightResource::QUADRADIC]);

		m_pBitStream->WriteF32X(m_pLightRes->GetSpotAngle());

		m_pBitStream->WriteF32X(m_pLightRes->GetRenderLight().GetIntensity());

		m_pBitStream->GetDataBlockX( pDataBlock );

		pDataBlock->SetBlockTypeX( BlockType_ResourceLightU3D );

		pDataBlock->SetPriorityX( 0 );

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
		pDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
		m_pLightRes->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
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

void CIFXLightResourceEncoder::SetObjectX( IFXUnknown& rObject )
{
	try
	{

		IFXCHECKX( rObject.QueryInterface( IID_IFXLightResource, (void**)&m_pLightRes ) );

		if ( NULL == m_pLightRes )
			throw IFXException( IFX_E_INVALID_POINTER );
	}

	catch ( ... )
	{
		throw;
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXLightResourceEncoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXLightResourceEncoder *pComponent = new CIFXLightResourceEncoder;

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
