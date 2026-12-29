//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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

#include "IFXCOM.h"
#include "IFXCoreCIDs.h"
#include "CIFXGlyph3DGenerator.h"
#include "IFXCheckX.h"
#include "IFXException.h"
#include "IFXGlyph2DCommands.h"
#include "CIFXGlyphCommandList.h"
#include "IFXExportingCIDs.h"

U32 CIFXGlyphCommandList::AddRef()
{
	return ++m_refCount;
}

U32 CIFXGlyphCommandList::Release()
{
	if ( !( --m_refCount ) )
	{
		delete this;

		return 0;
	}

	return m_refCount;
}

IFXRESULT CIFXGlyphCommandList::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT result  = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXGlyphCommandList )
		{
			*ppInterface = ( IFXGlyphCommandList* ) this;
		}
		else if ( interfaceId == IID_IFXUnknown )
		{
			*ppInterface = ( IFXUnknown* ) this;
		}
		else
		{
			*ppInterface = NULL;

			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXGlyphCommandList::AddTagBlock( IFXGlyph2DCommands::EGLYPH_TYPE comType, F64 x, F64 y )
{
	IFXRESULT result = IFX_OK;
	IFXGlyphTagBlock* pCom = NULL;
	if( !m_pData )
	{
		result = IFXCreateComponent( CID_IFXSimpleList, IID_IFXSimpleList, (void**)&m_pData );
		if( IFXSUCCESS( result ) && m_pData )
			m_pData->Initialize( 1 );
	}
	if( IFXSUCCESS( result ) && m_pData )
	{
		result = IFXCreateComponent( CID_IFXGlyphTagBlock, IID_IFXGlyphTagBlock, (void**)&pCom );
	}
	if( IFXSUCCESS( result ) )
	{
		IFXUnknown* pUnknown = NULL;
		U32 idx = 0;
		pCom->SetType( comType );
		pCom->SetData( x, y );
		pCom->QueryInterface( IID_IFXUnknown, (void**)&pUnknown );
		IFXRELEASE( pCom );
		result = m_pData->Add( pUnknown, &idx );
		IFXRELEASE( pUnknown );
	}
	return result;
}

IFXRESULT CIFXGlyphCommandList::AddMoveToBlock( F64 x, F64 y )
{
	IFXRESULT result = IFX_OK;
	IFXGlyphMoveToBlock* pCom = NULL;
	if( !m_pData )
	{
		result = IFXCreateComponent( CID_IFXSimpleList, IID_IFXSimpleList, (void**)&m_pData );
		if( IFXSUCCESS( result ) && m_pData )
			m_pData->Initialize( 1 );
	}
	if( IFXSUCCESS( result ) && m_pData )
	{
		result = IFXCreateComponent( CID_IFXGlyphMoveToBlock, IID_IFXGlyphMoveToBlock, (void**)&pCom );
	}
	if( IFXSUCCESS( result ) )
	{
		IFXUnknown* pUnknown = NULL;
		U32 idx = 0;
		pCom->SetType( IFXGlyph2DCommands::IGG_TYPE_MOVETO );
		pCom->SetData( x, y );
		pCom->QueryInterface( IID_IFXUnknown, (void**)&pUnknown );
		IFXRELEASE( pCom );
		result = m_pData->Add( pUnknown, &idx );
		IFXRELEASE( pUnknown );
	}
	return result;
}

IFXRESULT CIFXGlyphCommandList::AddLineToBlock( F64 x, F64 y )
{
	IFXRESULT result = IFX_OK;
	IFXGlyphLineToBlock* pCom = NULL;
	if( !m_pData )
	{
		result = IFXCreateComponent( CID_IFXSimpleList, IID_IFXSimpleList, (void**)&m_pData );
		if( IFXSUCCESS( result ) && m_pData )
			m_pData->Initialize( 1 );
	}
	if( IFXSUCCESS( result ) && m_pData )
	{
		result = IFXCreateComponent( CID_IFXGlyphLineToBlock, IID_IFXGlyphLineToBlock, (void**)&pCom );
	}
	if( IFXSUCCESS( result ) )
	{
		IFXUnknown* pUnknown = NULL;
		U32 idx = 0;
		pCom->SetType( IFXGlyph2DCommands::IGG_TYPE_LINETO );
		pCom->SetData( x, y );
		pCom->QueryInterface( IID_IFXUnknown, (void**)&pUnknown );
		IFXRELEASE( pCom );
		result = m_pData->Add( pUnknown, &idx );
		IFXRELEASE( pUnknown );
	}
	return result;
}

IFXRESULT CIFXGlyphCommandList::AddCurveToBlock( F64 x1, F64 y1, F64 x2, F64 y2, F64 x3, F64 y3, U32 numSteps )
{
	IFXRESULT result = IFX_OK;
	IFXGlyphCurveToBlock* pCom = NULL;
	if( !m_pData )
	{
		result = IFXCreateComponent( CID_IFXSimpleList, IID_IFXSimpleList, (void**)&m_pData );
		if( IFXSUCCESS( result ) && m_pData )
			m_pData->Initialize( 1 );
	}
	if( IFXSUCCESS( result ) && m_pData )
	{
		result = IFXCreateComponent( CID_IFXGlyphCurveToBlock, IID_IFXGlyphCurveToBlock, (void**)&pCom );
	}
	if( IFXSUCCESS( result ) )
	{
		IFXUnknown* pUnknown = NULL;
		U32 idx = 0;
		pCom->SetType( IFXGlyph2DCommands::IGG_TYPE_CURVETO );
		pCom->SetData( x1, y1, x2, y2, x3, y3, numSteps );
		pCom->QueryInterface( IID_IFXUnknown, (void**)&pUnknown );
		IFXRELEASE( pCom );
		result = m_pData->Add( pUnknown, &idx );
		IFXRELEASE( pUnknown );
	}
	return result;
}

IFXRESULT CIFXGlyphCommandList::GetList( IFXSimpleList** ppList )
{
	m_pData->AddRef();
	*ppList = m_pData;
	return IFX_OK;
}

CIFXGlyphCommandList::CIFXGlyphCommandList()
{
	m_pData = NULL;
	m_refCount = 0;
}

CIFXGlyphCommandList::~CIFXGlyphCommandList() {

	IFXRELEASE(m_pData);
}

IFXRESULT CIFXGlyphCommandList::RobustConstructor()
{
	return IFX_OK;
}

IFXRESULT IFXAPI_CALLTYPE CIFXGlyphCommandList_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT result  = IFX_OK;

	if ( ppInterface )
	{

		CIFXGlyphCommandList *pComponent = new CIFXGlyphCommandList;

		if ( pComponent )
		{

			pComponent->AddRef();

			result = pComponent->RobustConstructor();

			if ( IFXSUCCESS( result ) )
				result = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}
