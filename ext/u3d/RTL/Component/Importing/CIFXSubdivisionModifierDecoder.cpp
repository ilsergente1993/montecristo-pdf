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
#include "IFXSubdivModifier.h"
#include "CIFXSubdivisionModifierDecoder.h"
#include "IFXCheckX.h"
#include "IFXBitStreamX.h"

CIFXSubdivisionModifierDecoder::CIFXSubdivisionModifierDecoder()
{
}

CIFXSubdivisionModifierDecoder::~CIFXSubdivisionModifierDecoder()
{
}

U32 CIFXSubdivisionModifierDecoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXSubdivisionModifierDecoder::Release()
{
	if ( 1 == m_uRefCount ) {
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXSubdivisionModifierDecoder::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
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

void CIFXSubdivisionModifierDecoder::InitializeX(const IFXLoadConfig &lc)
{
	IFXModifierBaseDecoder::InitializeX(lc);
}

void CIFXSubdivisionModifierDecoder::PutNextBlockX( IFXDataBlockX &rDataBlockX )
{
	if(NULL == m_pDataBlockQueueX) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	m_pDataBlockQueueX->AppendBlockX( rDataBlockX );
	CreateObjectX(rDataBlockX, CID_IFXSubdivModifier);
}

void CIFXSubdivisionModifierDecoder::TransferX(IFXRESULT &rWarningPartialTransfer)
{
	if(NULL == m_pCoreServices || NULL == m_pObject) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	BOOL bDone = FALSE;
	while ( IFX_OK == bDone) {

		IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
		m_pDataBlockQueueX->GetNextBlockX( pDataBlockX, bDone);

		if(pDataBlockX) {

			ProcessSubdivisionModifierBlockX(*pDataBlockX);
		}
	}

	rWarningPartialTransfer = IFX_OK;
}

void CIFXSubdivisionModifierDecoder::ProcessSubdivisionModifierBlockX( IFXDataBlockX &rDataBlockX )
{

	IFXDECLARELOCAL(IFXSubdivModifier,pSubdivisionModifier);
	IFXCHECKX(m_pObject->QueryInterface( IID_IFXSubdivModifier, (void**)&pSubdivisionModifier ));

	IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
	IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
	rDataBlockX.QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
	m_pObject->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
	pObjectMD->AppendX(pBlockMD);

	IFXDECLARELOCAL( IFXBitStreamX, pBitStreamX );
	{
		IFXCHECKX(IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pBitStreamX ));
		pBitStreamX->SetDataBlockX( rDataBlockX );
	}

	pBitStreamX->ReadIFXStringX( m_stringObjectName);
	IFXDECLARELOCAL(IFXNameMap, pNameMap);
	m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
	IFXCHECKX(pNameMap->Map(m_uLoadId, m_ePalette, m_stringObjectName));

	pBitStreamX->ReadU32X( m_uChainPosition );

	U32 uTemp = 0;
	BOOL bTemp;
	pBitStreamX->ReadU32X( uTemp );
	bTemp = (uTemp & 0x00000001) ? TRUE : FALSE;
	IFXCHECKX(pSubdivisionModifier->SetEnable( bTemp ));
	bTemp = (uTemp & 0x00000002) ? TRUE : FALSE;
	IFXCHECKX(pSubdivisionModifier->SetAdaptive( bTemp ));

	pBitStreamX->ReadU32X( uTemp );
	IFXCHECKX(pSubdivisionModifier->SetDepth( uTemp ));

	F32  fTemp = 0.0f;
	pBitStreamX->ReadF32X( fTemp );
	IFXCHECKX(pSubdivisionModifier->SetTension( fTemp ));

	pBitStreamX->ReadF32X(fTemp );
	IFXCHECKX(pSubdivisionModifier->SetError( fTemp ));
}

IFXRESULT IFXAPI_CALLTYPE CIFXSubdivisionModifierDecoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		CIFXSubdivisionModifierDecoder *pComponent = new CIFXSubdivisionModifierDecoder;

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
