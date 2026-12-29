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
#include "CIFXBoneWeightsModifierDecoder.h"
#include "IFXBoneWeightsModifier.h"
#include "IFXCheckX.h"

CIFXBoneWeightsModifierDecoder::CIFXBoneWeightsModifierDecoder()
{
}

CIFXBoneWeightsModifierDecoder::~CIFXBoneWeightsModifierDecoder()
{
}

U32 CIFXBoneWeightsModifierDecoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXBoneWeightsModifierDecoder::Release()
{
	if ( 1 == m_uRefCount ) {
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXBoneWeightsModifierDecoder::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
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

	IFXRETURN(rc);
}

void CIFXBoneWeightsModifierDecoder::InitializeX(const IFXLoadConfig &lc)
{
	IFXModifierBaseDecoder::InitializeX(lc);
}

void CIFXBoneWeightsModifierDecoder::PutNextBlockX( IFXDataBlockX &rDataBlockX )
{
	if(NULL == m_pDataBlockQueueX) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	m_pDataBlockQueueX->AppendBlockX( rDataBlockX );
	CreateObjectX(rDataBlockX, CID_IFXBoneWeightsModifier);
}

void CIFXBoneWeightsModifierDecoder::TransferX(IFXRESULT &rWarningPartialTransfer)
{
	if(NULL == m_pCoreServices || NULL == m_pObject) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	BOOL bDone = FALSE;
	while ( IFX_OK == bDone) {

		IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
		m_pDataBlockQueueX->GetNextBlockX( pDataBlockX, bDone);

		if(pDataBlockX) {

			ProcessBoneWeightsModifierBlockX(*pDataBlockX);
		}
	}

	rWarningPartialTransfer = IFX_OK;
}

void CIFXBoneWeightsModifierDecoder::ProcessBoneWeightsModifierBlockX( IFXDataBlockX &rDataBlockX )
{

	IFXDECLARELOCAL(IFXBoneWeightsModifier, pBoneWeightsModifier);
	IFXCHECKX(m_pObject->QueryInterface( IID_IFXBoneWeightsModifier, (void**)&pBoneWeightsModifier ));

	IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
	IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
	rDataBlockX.QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
	m_pObject->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
	pObjectMD->AppendX(pBlockMD);

	IFXDECLARELOCAL( IFXBitStreamCompressedX, pBitStreamX );

	IFXCHECKX(IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamCompressedX, (void**)&pBitStreamX ));
	IFXDECLARELOCAL(IFXNameMap, pNameMap);
	m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
	U32 uProfile;
	pNameMap->GetProfile(m_uLoadId, uProfile);
	pBitStreamX->SetNoCompressionMode((uProfile & IFXPROFILE_NOCOMPRESSION) ? TRUE : FALSE);

	pBitStreamX->SetDataBlockX( rDataBlockX );

	pBitStreamX->ReadIFXStringX( m_stringObjectName);
	IFXCHECKX(pNameMap->Map(m_uLoadId, m_ePalette, m_stringObjectName));

	pBitStreamX->ReadU32X( m_uChainPosition );

	U32 uTemp, uPosCount, i, j, uWeightCnt;
	F32 fTemp;
	U32 uCnt = 0;

	pBitStreamX->ReadU32X( uTemp );

	F32 fInvQuant = 1.0f;
	pBitStreamX->ReadF32X( fInvQuant );

	pBitStreamX->ReadU32X( uPosCount );

	if( uPosCount > (1u << 24) ||
		(U64)uPosCount > (U64)pBitStreamX->GetRemainingBytesX() * 64 + 64 )
		IFXCHECKX( IFX_E_INVALID_FILE );

	IFXCHECKX( pBoneWeightsModifier->SetTotalBoneWeightCountForAuthorMesh( uPosCount ) );
	U32 *pBoneIDs = NULL;
	F32 *pWeights = NULL;

	for( i = 0; i < uPosCount; i++ )
	{

		pBitStreamX->ReadCompressedU32X( uACContextBoneWeightCount, uWeightCnt );

		if( uWeightCnt > 0 )
		{

			if( uWeightCnt > 4096 )
				IFXCHECKX( IFX_E_INVALID_FILE );
			pBoneIDs = new U32[ uWeightCnt ];
			pWeights = new F32[ uWeightCnt ];
			if( !pBoneIDs || !pWeights )
			{
				IFXDELETE_ARRAY(pWeights);
				IFXDELETE_ARRAY(pBoneIDs);
				IFXCHECKX( IFX_E_OUT_OF_MEMORY );
			}
			uCnt += uWeightCnt;

			for( j = 0; j < uWeightCnt; j++ )
			{
				pBitStreamX->ReadCompressedU32X( uACContextBoneWeightBoneID, uTemp );
				pBoneIDs[j] = uTemp;
			}

			F32 fSum = 0.0f;
			fTemp = 0.0f;
			for( j = 0; j < (uWeightCnt - 1); j++ )
			{
				pBitStreamX->ReadCompressedU32X( uACContextBoneWeightBoneWeight, uTemp );
				fTemp = uTemp * fInvQuant;
				pWeights[j] = fTemp;
				fSum += fTemp;
			}
			pWeights[ uWeightCnt - 1 ] = 1.0f - fSum;

			IFXCHECKX( pBoneWeightsModifier->SetBoneWeightsForAuthorMesh( i, uWeightCnt, pBoneIDs, pWeights ) );

			IFXDELETE_ARRAY(pWeights);
			IFXDELETE_ARRAY(pBoneIDs);
		}
		else
		{

		}
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXBoneWeightsModifierDecoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		CIFXBoneWeightsModifierDecoder *pComponent = new CIFXBoneWeightsModifierDecoder;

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
