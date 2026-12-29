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

#include "CIFXViewResourceEncoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXException.h"
#include "IFXPalette.h"
#include "IFXView.h"
#include "IFXMetaDataX.h"
#include "IFXAutoRelease.h"

CIFXViewResourceEncoder::CIFXViewResourceEncoder()
{
	m_bInitialized = FALSE;
	m_uRefCount = 0;
	m_pViewRes = NULL;
}

CIFXViewResourceEncoder::~CIFXViewResourceEncoder()
{
	IFXRELEASE( m_pViewRes );
}

U32 CIFXViewResourceEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXViewResourceEncoder::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXViewResourceEncoder::QueryInterface( IFXREFIID	interfaceId,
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

void CIFXViewResourceEncoder::EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units )
{
	IFXDataBlockX*	pDataBlock = NULL;
	IFXPalette*		pNodePalette = NULL;
	BOOL			bTemp = 0;

	try
	{

		if ( FALSE == CIFXViewResourceEncoder::m_bInitialized )
			throw IFXException( IFX_E_NOT_INITIALIZED );

		if( units <= 0.0f )
			throw IFXException( IFX_E_INVALID_RANGE );

		IFXCHECKX(m_pSceneGraph->GetPalette( IFXSceneGraph::NODE, &pNodePalette ));

		if ( NULL == m_pViewRes )
			throw IFXException( IFX_E_CANNOT_FIND );

		m_pBitStream->WriteIFXStringX( rName );

		U32 i = 0;
		U32 uNumPasses = 0;
		uNumPasses = m_pViewRes->GetNumRenderPasses();
		m_pBitStream->WriteU32X(uNumPasses);

		for(i = 0; i < uNumPasses; i++)
		{
			IFXString tempString;

			IFXCHECKX(m_pViewRes->SetCurrentRenderPass(i));

			U32 nodeIndex = 0, nodeInstance = 0;

			IFXCHECKX( m_pViewRes->GetRootNode( &nodeIndex, &nodeInstance ) );
			IFXCHECKX( pNodePalette->GetName( nodeIndex, &tempString ) );
			m_pBitStream->WriteIFXStringX( tempString );

			U32 uRenderAttributes = 0x00000000;

			IFXCHECKX(m_pViewRes->GetFogEnableValue(&bTemp));
			uRenderAttributes |= ((U8)(bTemp != 0)) * 0x00000001;

			m_pBitStream->WriteU32X( uRenderAttributes );

			m_pBitStream->WriteU32X((U32)m_pViewRes->GetRenderFog().GetMode());

			const F32* pfColor = m_pViewRes->GetRenderFog().GetColor().RawConst();
			m_pBitStream->WriteF32X(pfColor[0]);
			m_pBitStream->WriteF32X(pfColor[1]);
			m_pBitStream->WriteF32X(pfColor[2]);
			m_pBitStream->WriteF32X(pfColor[3]);

			m_pBitStream->WriteF32X(m_pViewRes->GetRenderFog().GetLinearNear()/(F32)units);

			m_pBitStream->WriteF32X(m_pViewRes->GetRenderFog().GetFar()/(F32)units);
		}

		m_pBitStream->GetDataBlockX( pDataBlock );

		pDataBlock->SetBlockTypeX( BlockType_ResourceViewU3D );

		pDataBlock->SetPriorityX(0);

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
		pDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
		m_pViewRes->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
		pBlockMD->AppendX(pObjectMD);

		rDataBlockQueue.AppendBlockX( *pDataBlock );

		IFXRELEASE( pNodePalette );
		IFXRELEASE( pDataBlock );
	}
	catch ( ... )
	{

		IFXRELEASE( pDataBlock );
		IFXRELEASE( pNodePalette );

		throw;
	}
}

void CIFXViewResourceEncoder::InitializeX( IFXCoreServices& rCoreServices )
{
	try
	{

		CIFXNodeBaseEncoder::Initialize( rCoreServices );

		if ( TRUE == CIFXNodeBaseEncoder::m_bInitialized )
			CIFXViewResourceEncoder::m_bInitialized = TRUE;
		else
			CIFXViewResourceEncoder::m_bInitialized = FALSE;
	}
	catch ( ... )
	{
		throw;
	}
}

void CIFXViewResourceEncoder::SetObjectX( IFXUnknown& rObject )
{
	try
	{
		IFXCHECKX( rObject.QueryInterface( IID_IFXViewResource, (void**)&m_pViewRes ) );

		if ( NULL == m_pViewRes )
			throw IFXException( IFX_E_UNSUPPORTED );
	}
	catch ( ... )
	{
		IFXRELEASE( m_pViewRes );

		throw;
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXViewResourceEncoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXViewResourceEncoder *pComponent = new CIFXViewResourceEncoder;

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
