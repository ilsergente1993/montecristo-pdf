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
#include "IFXGlyph2DModifier.h"
#include "CIFXGlyphModifierDecoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXBitStreamX.h"

CIFXGlyphGeneratorDecoder::CIFXGlyphGeneratorDecoder() :
	m_unitsScale(1.0f)
{
}

CIFXGlyphGeneratorDecoder::~CIFXGlyphGeneratorDecoder()
{
}

U32 CIFXGlyphGeneratorDecoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXGlyphGeneratorDecoder::Release()
{
	if ( 1 == m_uRefCount ) {
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXGlyphGeneratorDecoder::QueryInterface( IFXREFIID  interfaceId, void** ppInterface )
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

void CIFXGlyphGeneratorDecoder::InitializeX(const IFXLoadConfig &lc)
{
	if( lc.m_units > 0.0f )
		m_unitsScale = lc.m_units;

	IFXModifierBaseDecoder::InitializeX(lc);
}

void CIFXGlyphGeneratorDecoder::PutNextBlockX( IFXDataBlockX &rDataBlockX )
{
	if(NULL == m_pDataBlockQueueX) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	m_pDataBlockQueueX->AppendBlockX( rDataBlockX );
	CreateObjectX(rDataBlockX, CID_IFXGlyph2DModifier);
}

void CIFXGlyphGeneratorDecoder::TransferX(IFXRESULT &rWarningPartialTransfer)
{
	if(NULL == m_pCoreServices || NULL == m_pObject) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	BOOL bDone = FALSE;
	while (FALSE == bDone) {

		IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
		m_pDataBlockQueueX->GetNextBlockX( pDataBlockX, bDone);

		if(pDataBlockX) {

			U32 uBlockType = 0;
			pDataBlockX->GetBlockTypeX( uBlockType );

			switch ( uBlockType ) {
	  case BlockType_Modifier2DGlyphU3D:
		  ProcessGlyph2DBlockX( *pDataBlockX );
		  break;
	  default:
		  break;
			}

		}
	}

	rWarningPartialTransfer = IFX_OK;
}

void CIFXGlyphGeneratorDecoder::ProcessGlyph2DBlockX( IFXDataBlockX &rDataBlockX )
{
	U32  uAttributes  = 0;
	IFXMatrix4x4 matrix;

	IFXDECLARELOCAL(IFXGlyph2DModifier,pGlyph2DModifier);
	IFXCHECKX(m_pObject->QueryInterface( IID_IFXGlyph2DModifier,(void**)&pGlyph2DModifier ) );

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

	pBitStreamX->ReadIFXStringX(m_stringObjectName);
	IFXDECLARELOCAL(IFXNameMap, pNameMap);
	m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
	IFXCHECKX(pNameMap->Map(m_uLoadId, m_ePalette, m_stringObjectName));

	pBitStreamX->ReadU32X( m_uChainPosition );

	pBitStreamX->ReadU32X( uAttributes );
	IFXCHECKX(pGlyph2DModifier->SetAttributes( uAttributes ) );

	U32 i       = 0;
	U32 j       = 0;
	U32 uListCount    = 0;
	U32 uCommandType  = 0;
	F32 fArray[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};

	pBitStreamX->ReadU32X( uListCount );

	for (i=0; i<uListCount; i++) {

		pBitStreamX->ReadU32X( uCommandType );

		switch ( uCommandType ) {
	case IFXGlyph2DCommands::IGG_TYPE_STARTGLYPHSTRING:
		IFXCHECKX(pGlyph2DModifier->StartGlyphString() );
		break ;

	case IFXGlyph2DCommands::IGG_TYPE_STARTGLYPH:
		IFXCHECKX(pGlyph2DModifier->StartGlyph() );
		break ;

	case IFXGlyph2DCommands::IGG_TYPE_STARTPATH:
		IFXCHECKX(pGlyph2DModifier->StartPath() );
		break ;

	case IFXGlyph2DCommands::IGG_TYPE_ENDPATH:
		IFXCHECKX(pGlyph2DModifier->EndPath() );
		break ;

	case IFXGlyph2DCommands::IGG_TYPE_ENDGLYPHSTRING:
		IFXCHECKX(pGlyph2DModifier->EndGlyphString() );
		break ;

	case IFXGlyph2DCommands::IGG_TYPE_MOVETO:
		{
			pBitStreamX->ReadF32X( fArray[0] );
			pBitStreamX->ReadF32X( fArray[1] );

			IFXCHECKX(pGlyph2DModifier->MoveTo( (F64)fArray[0],(F64)fArray[1] ) );
		}
		break ;

	case IFXGlyph2DCommands::IGG_TYPE_LINETO:
		{
			pBitStreamX->ReadF32X( fArray[0] );
			pBitStreamX->ReadF32X( fArray[1] );
			IFXCHECKX(pGlyph2DModifier->LineTo( (F64)fArray[0],(F64)fArray[1] ) );
		}
		break ;

	case IFXGlyph2DCommands::IGG_TYPE_CURVETO:
		{
			for (j=0; j <= 5; j++) {
				pBitStreamX->ReadF32X( fArray[j] );
			}

			IFXCHECKX(pGlyph2DModifier->CurveTo( (F64)fArray[0],
				(F64)fArray[1],
				(F64)fArray[2],
				(F64)fArray[3],
				(F64)fArray[4],
				(F64)fArray[5] ) );
		}
		break;

	case IFXGlyph2DCommands::IGG_TYPE_ENDGLYPH:
		{
			pBitStreamX->ReadF32X( fArray[0] );
			pBitStreamX->ReadF32X( fArray[1] );

			IFXCHECKX(pGlyph2DModifier->EndGlyph( (F64)fArray[0],  (F64)fArray[1] ) );
		}
		break ;

	default:
		IFXCHECKX(IFX_E_UNDEFINED);
		break ;
		}
	}

	F32* pElement = matrix.Raw();

	U32 ii;
	for ( ii = 0; ii < 16 ; ii++)
		pBitStreamX->ReadF32X(pElement[ii]);

	matrix.Scale( IFXVector3((F32)m_unitsScale, (F32)m_unitsScale, (F32)m_unitsScale) );

	IFXCHECKX(pGlyph2DModifier->SetTransform(matrix));

}

IFXRESULT IFXAPI_CALLTYPE CIFXGlyphGeneratorDecoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {

		CIFXGlyphGeneratorDecoder *pComponent = new CIFXGlyphGeneratorDecoder;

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
