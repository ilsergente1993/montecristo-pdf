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
//  CIFXGlyphGeneratorEncoder.cpp
//
//  DESCRIPTION:
//    Implementation of the CIFXGlyphGeneratorEncoder.
//    The CIFXGlyphGeneratorEncoder contains 2d glyph modifier encoding
//    functionality that is used by the write manager.
//
//*****************************************************************************

#include "CIFXGlyphModifierEncoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXCoreCIDs.h"
#include "IFXException.h"
#include "IFXGlyph2DModifier.h"

CIFXGlyphGeneratorEncoder::CIFXGlyphGeneratorEncoder() :
IFXDEFINEMEMBER(m_pModifier)
{
	m_bInitialized = FALSE;
	m_pBitStream = NULL;
	m_pCoreServices = NULL;
	m_pObject = NULL;
	m_uRefCount = 0;
}

CIFXGlyphGeneratorEncoder::~CIFXGlyphGeneratorEncoder()
{
	IFXRELEASE( m_pBitStream );
	IFXRELEASE( m_pCoreServices );
	IFXRELEASE( m_pObject );
}

U32 CIFXGlyphGeneratorEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXGlyphGeneratorEncoder::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXGlyphGeneratorEncoder::QueryInterface( IFXREFIID  interfaceId,
													void**   ppInterface )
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

void CIFXGlyphGeneratorEncoder::EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units )
{
	IFXGlyph2DModifier*  pGlyph2DModifier = NULL;
	IFXSimpleList*      pGlyphList = NULL;
	IFXUnknown*       pUnk = NULL;
	IFXGlyph2DCommands*   pGlyphCommand = NULL;
	IFXGlyphCurveToBlock* pGlyphCurveTo = NULL;
	IFXGlyphLineToBlock*  pGlyphLineTo = NULL;
	IFXGlyphMoveToBlock*  pGlyphMoveTo = NULL;
	IFXGlyphTagBlock*  pGlyphTag = NULL;

	U32           uAttributes = 0;
	IFXMatrix4x4 offsetMatrix;

	try
	{

		if ( FALSE == m_bInitialized )
			throw IFXException( IFX_E_NOT_INITIALIZED );
		if ( NULL == m_pObject )
			throw IFXException( IFX_E_CANNOT_FIND );

		IFXCHECKX( m_pObject->QueryInterface( IID_IFXGlyph2DModifier, (void**)&pGlyph2DModifier ) );

		m_pBitStream->WriteIFXStringX( rName );

		U32 uTemp = 0;
		IFXCHECKX( m_pModifier->GetModifierChainIndex( uTemp ) );
		m_pBitStream->WriteU32X( uTemp );

		IFXCHECKX( pGlyph2DModifier->GetAttributes( &uAttributes ) );
		m_pBitStream->WriteU32X( uAttributes );

		U32 i = 0;
		U32 j = 0;
		U32 uListCount = 0;
		U32 uCommandType = 0;
		U32 attr = 0;
		F64 fDoubleArray[6] = {0.0};

		IFXCHECKX( pGlyph2DModifier->GetGlyphCommandList( &pGlyphList ) );

		if ( NULL != pGlyphList )
		{
			IFXCHECKX( pGlyphList->GetCount( &uListCount ) );
			m_pBitStream->WriteU32X( uListCount );

			for (i=0; (i < uListCount); i++)
			{
				IFXCHECKX( pGlyphList->Get( i, &pUnk ) );

				if ( NULL != pUnk )
				{

					IFXCHECKX( pUnk->QueryInterface( IID_IFXGlyph2DCommands, (void**)&pGlyphCommand ) );
					IFXCHECKX( pGlyphCommand->GetType( (IFXGlyph2DCommands::EGLYPH_TYPE*)&uCommandType ) );
					IFXCHECKX( pGlyphCommand->GetAttributes( &attr ) );
					m_pBitStream->WriteU32X( uCommandType );

					switch( uCommandType )
					{
					case IFXGlyph2DCommands::IGG_TYPE_STARTGLYPHSTRING:
					case IFXGlyph2DCommands::IGG_TYPE_STARTGLYPH:
					case IFXGlyph2DCommands::IGG_TYPE_STARTPATH:
					case IFXGlyph2DCommands::IGG_TYPE_ENDPATH:
					case IFXGlyph2DCommands::IGG_TYPE_ENDGLYPHSTRING:
						break;

					case IFXGlyph2DCommands::IGG_TYPE_MOVETO:
						{

							IFXCHECKX( pGlyphCommand->QueryInterface( IID_IFXGlyphMoveToBlock,
								(void**)&pGlyphMoveTo ) );
							IFXCHECKX( pGlyphMoveTo->GetData( &fDoubleArray[0],
								&fDoubleArray[1] ) );

							IFXRELEASE( pGlyphMoveTo );

							m_pBitStream->WriteF32X( (F32)fDoubleArray[0] );
							m_pBitStream->WriteF32X( (F32)fDoubleArray[1] );
						}
						break;

					case IFXGlyph2DCommands::IGG_TYPE_LINETO:
						{

							IFXCHECKX( pGlyphCommand->QueryInterface( IID_IFXGlyphLineToBlock,
								(void**)&pGlyphLineTo ) );
							IFXCHECKX( pGlyphLineTo->GetData( &fDoubleArray[0],
								&fDoubleArray[1] ) );

							IFXRELEASE( pGlyphLineTo );

							m_pBitStream->WriteF32X( (F32)fDoubleArray[0] );
							m_pBitStream->WriteF32X( (F32)fDoubleArray[1] );
						}
						break;

					case IFXGlyph2DCommands::IGG_TYPE_CURVETO:
						{

							IFXCHECKX( pGlyphCommand->QueryInterface( IID_IFXGlyphCurveToBlock,
								(void**)&pGlyphCurveTo ) );
							IFXCHECKX( pGlyphCurveTo->GetData( &fDoubleArray[0],
								&fDoubleArray[1],
								&fDoubleArray[2],
								&fDoubleArray[3],
								&fDoubleArray[4],
								&fDoubleArray[5],
								&uTemp ) );
							IFXRELEASE( pGlyphCurveTo );

							for (j=0; (j <= 5); j++)
								m_pBitStream->WriteF32X( (F32)fDoubleArray[j] );
						}
						break;

					case IFXGlyph2DCommands::IGG_TYPE_ENDGLYPH:
						{

							IFXCHECKX( pGlyphCommand->QueryInterface( IID_IFXGlyphTagBlock,
								(void**)&pGlyphTag ) );
							IFXCHECKX( pGlyphTag->GetData( &fDoubleArray[0],
								&fDoubleArray[1] ) );

							IFXRELEASE( pGlyphTag );

							m_pBitStream->WriteF32X( (F32)fDoubleArray[0] );
							m_pBitStream->WriteF32X( (F32)fDoubleArray[1] );
						}
						break ;

					default:
						IFXCHECKX(IFX_E_UNDEFINED);
						break ;
					}

					IFXRELEASE( pGlyphCommand );
				}

				IFXRELEASE( pUnk );
			}
		}

		IFXRELEASE( pGlyphList );

		offsetMatrix = pGlyph2DModifier->GetTransform();

		F32 recUnits = 1.0f/(F32)units;
		offsetMatrix.Scale( IFXVector3(recUnits,recUnits,recUnits) );

		F32* pElement = offsetMatrix.Raw();
		U32 ii;
		for ( ii = 0; ii < 16; ii++)
			m_pBitStream->WriteF32X(pElement[ii]);

		IFXDECLARELOCAL(IFXDataBlockX, pDataBlock);

		m_pBitStream->GetDataBlockX(pDataBlock);

		pDataBlock->SetBlockTypeX(BlockType_Modifier2DGlyphU3D);

		pDataBlock->SetPriorityX(0);

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
		pDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
		m_pModifier->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
		pBlockMD->AppendX(pObjectMD);

		rDataBlockQueue.AppendBlockX(*pDataBlock);

		IFXRELEASE( pGlyph2DModifier );
	}
	catch ( ... )
	{
		IFXRELEASE( pGlyph2DModifier );
		IFXRELEASE( pGlyphList );
		IFXRELEASE( pUnk );
		IFXRELEASE( pGlyphCommand );
		IFXRELEASE( pGlyphCurveTo );
		IFXRELEASE( pGlyphLineTo );
		IFXRELEASE( pGlyphMoveTo );
		throw;
	}
}

void CIFXGlyphGeneratorEncoder::InitializeX( IFXCoreServices& rCoreServices )
{
	try
	{

		IFXRELEASE( m_pCoreServices )
			m_pCoreServices = &rCoreServices;
		m_pCoreServices->AddRef();

		IFXRELEASE( m_pBitStream );
		IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&m_pBitStream );

		m_bInitialized = TRUE;
	}
	catch ( ... )
	{
		IFXRELEASE( m_pCoreServices );
		IFXRELEASE( m_pBitStream );
		throw;
	}
}

void CIFXGlyphGeneratorEncoder::SetObjectX( IFXUnknown& rObject )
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

IFXRESULT IFXAPI_CALLTYPE CIFXGlyphGeneratorEncoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXGlyphGeneratorEncoder *pComponent = new CIFXGlyphGeneratorEncoder;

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
