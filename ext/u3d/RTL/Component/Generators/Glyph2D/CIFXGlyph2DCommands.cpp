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
//
//  CIFXGlyph2DCommands.cpp
//
//  DESCRIPTION
//    Implementation file for the block generator classes.
//
//  NOTES
//      None.
//
//***************************************************************************
#include "CIFXGlyph2DCommands.h"

CIFXGlyphTagBlock::CIFXGlyphTagBlock() {
	m_uRefCount = 0;
	m_eType = IGG_TYPE_STARTGLYPHSTRING;
	m_x = 0;
	m_y = 0;
}
CIFXGlyphTagBlock::~CIFXGlyphTagBlock() {
}

IFXRESULT CIFXGlyphTagBlock::GetType(EGLYPH_TYPE* pType) const
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pType)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
		*pType = m_eType;

	return iResult;
}

IFXRESULT CIFXGlyphTagBlock::SetType(const EGLYPH_TYPE eType)
{
	IFXRESULT iResult = IFX_OK;

	m_eType = eType;

	return iResult;
}

IFXRESULT CIFXGlyphTagBlock::GetAttributes(U32* pAttr) const
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pAttr)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
		*pAttr = m_attr;

	return iResult;
}

IFXRESULT CIFXGlyphTagBlock::SetAttributes(const U32 attr)
{
	IFXRESULT iResult = IFX_OK;

	m_attr = attr;

	return iResult;
}

U32 CIFXGlyphTagBlock::AddRef(void) {
	return ++m_uRefCount;
}

U32 CIFXGlyphTagBlock::Release(void) {
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXGlyphTagBlock::QueryInterface( IFXREFIID interfaceId, void** ppInterface ){
	IFXRESULT result  = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXGlyphTagBlock )
			*ppInterface = ( IFXGlyphTagBlock* ) this;
		else if ( interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXUnknown* ) this;
		else if ( interfaceId == IID_IFXGlyph2DCommands )
			*ppInterface = ( IFXGlyph2DCommands* ) this;
		else
		{
			*ppInterface = NULL;

			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			( ( IFXUnknown* ) *ppInterface )->AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;

}

IFXRESULT IFXAPI_CALLTYPE CIFXGlyphTagBlock_Factory( IFXREFIID  interfaceId,
									void**    ppInterface )
{
	IFXRESULT result;

	if ( ppInterface )
	{

		CIFXGlyphTagBlock *pComponent = new CIFXGlyphTagBlock;

		if ( pComponent )
		{

			pComponent->AddRef();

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

IFXRESULT CIFXGlyphTagBlock::GetData(F64* px, F64* py) const
{

	IFXRESULT iResult = IFX_OK;

	if(NULL == px || NULL == py )
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult)) {
		*px = m_x;
		*py = m_y;
	}

	return iResult;
}

IFXRESULT CIFXGlyphTagBlock::SetData(const F64 x, const F64 y)
{
	IFXRESULT iResult = IFX_OK;

	m_x = x;
	m_y = y;

	return iResult;
}

CIFXGlyphMoveToBlock::CIFXGlyphMoveToBlock() {
	m_uRefCount = 0;
	m_eType = IGG_TYPE_MOVETO;
	m_x = 0;
	m_y = 0;
}
CIFXGlyphMoveToBlock::~CIFXGlyphMoveToBlock() {
}

IFXRESULT CIFXGlyphMoveToBlock::GetType(EGLYPH_TYPE* pType) const
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pType)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
		*pType = m_eType;

	return iResult;
}

IFXRESULT CIFXGlyphMoveToBlock::SetType(const EGLYPH_TYPE eType)
{
	IFXRESULT iResult = IFX_OK;

	m_eType = eType;

	return iResult;
}

IFXRESULT CIFXGlyphMoveToBlock::GetData(F64* px, F64* py) const
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == px || NULL == py)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult)) {
		*px = m_x;
		*py = m_y;
	}

	return iResult;
}

IFXRESULT CIFXGlyphMoveToBlock::GetAttributes(U32* pAttr) const
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pAttr)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
		*pAttr = m_attr;

	return iResult;
}

IFXRESULT CIFXGlyphMoveToBlock::SetAttributes(const U32 attr)
{
	IFXRESULT iResult = IFX_OK;

	m_attr = attr;

	return iResult;
}

IFXRESULT CIFXGlyphMoveToBlock::SetData(const F64 x, const F64 y)
{
	IFXRESULT iResult = IFX_OK;

	m_x = x;
	m_y = y;
	return iResult;
}

U32 CIFXGlyphMoveToBlock::AddRef(void) {
	return ++m_uRefCount;
}

U32 CIFXGlyphMoveToBlock::Release(void) {
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXGlyphMoveToBlock::QueryInterface( IFXREFIID interfaceId, void** ppInterface ){
	IFXRESULT result  = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXGlyphMoveToBlock )
			*ppInterface = ( IFXGlyphMoveToBlock* ) this;
		else if ( interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXUnknown* ) this;
		else if ( interfaceId == IID_IFXGlyph2DCommands )
			*ppInterface = ( IFXGlyph2DCommands* ) this;

		else
		{
			*ppInterface = NULL;

			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			( ( IFXUnknown* ) *ppInterface )->AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;

}

IFXRESULT IFXAPI_CALLTYPE CIFXGlyphMoveToBlock_Factory( IFXREFIID interfaceId,
									   void**    ppInterface )
{
	IFXRESULT result;

	if ( ppInterface )
	{

		CIFXGlyphMoveToBlock  *pComponent = new CIFXGlyphMoveToBlock;

		if ( pComponent )
		{

			pComponent->AddRef();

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

CIFXGlyphLineToBlock::CIFXGlyphLineToBlock() {
	m_uRefCount = 0;
	m_eType = IGG_TYPE_LINETO;
	m_x = 0;
	m_y = 0;
}
CIFXGlyphLineToBlock::~CIFXGlyphLineToBlock() {
}

IFXRESULT CIFXGlyphLineToBlock::GetType(EGLYPH_TYPE* pType) const
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pType)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
		*pType = m_eType;

	return iResult;
}

IFXRESULT CIFXGlyphLineToBlock::SetType(const EGLYPH_TYPE eType)
{
	IFXRESULT iResult = IFX_OK;

	m_eType = eType;

	return iResult;
}

IFXRESULT CIFXGlyphLineToBlock::GetAttributes(U32* pAttr) const
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pAttr)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
		*pAttr = m_attr;

	return iResult;
}

IFXRESULT CIFXGlyphLineToBlock::SetAttributes(const U32 attr)
{
	IFXRESULT iResult = IFX_OK;

	m_attr = attr;

	return iResult;
}

IFXRESULT CIFXGlyphLineToBlock::GetData(F64* px, F64* py) const
{

	IFXRESULT iResult = IFX_OK;

	if(NULL == px || NULL == py )
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult)) {
		*px = m_x;
		*py = m_y;
	}

	return iResult;
}

IFXRESULT CIFXGlyphLineToBlock::SetData(const F64 x, const F64 y)
{
	IFXRESULT iResult = IFX_OK;

	m_x = x;
	m_y = y;

	return iResult;
}

U32 CIFXGlyphLineToBlock::AddRef(void) {
	return ++m_uRefCount;
}

U32 CIFXGlyphLineToBlock::Release(void) {
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXGlyphLineToBlock::QueryInterface( IFXREFIID interfaceId, void** ppInterface ){
	IFXRESULT result  = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXGlyphLineToBlock )
			*ppInterface = ( IFXGlyphLineToBlock* ) this;
		else if ( interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXUnknown* ) this;
		else if ( interfaceId == IID_IFXGlyph2DCommands )
			*ppInterface = ( IFXGlyph2DCommands* ) this;
		else
		{
			*ppInterface = NULL;

			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			( ( IFXUnknown* ) *ppInterface )->AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;

}

IFXRESULT IFXAPI_CALLTYPE CIFXGlyphLineToBlock_Factory( IFXREFIID interfaceId,
									   void**    ppInterface )
{
	IFXRESULT result;

	if ( ppInterface )
	{

		CIFXGlyphLineToBlock  *pComponent = new CIFXGlyphLineToBlock;

		if ( pComponent )
		{

			pComponent->AddRef();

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

CIFXGlyphCurveToBlock::CIFXGlyphCurveToBlock() {
	m_uRefCount = 0;
	m_eType = IGG_TYPE_CURVETO;
	m_Cx1 = 0;
	m_Cy1 = 0;
	m_Cx2 = 0;
	m_Cy2 = 0;
	m_Ax = 0;
	m_Ay = 0;
	m_uNumberOfCurveSteps = 0;
}
CIFXGlyphCurveToBlock::~CIFXGlyphCurveToBlock() {
}

IFXRESULT CIFXGlyphCurveToBlock::GetType(EGLYPH_TYPE* pType) const
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pType)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
		*pType = m_eType;

	return iResult;
}

IFXRESULT CIFXGlyphCurveToBlock::SetType(const EGLYPH_TYPE eType)
{
	IFXRESULT iResult = IFX_OK;

	m_eType = eType;

	return iResult;
}

IFXRESULT CIFXGlyphCurveToBlock::GetAttributes(U32* pAttr) const
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pAttr)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
		*pAttr = m_attr;

	return iResult;
}

IFXRESULT CIFXGlyphCurveToBlock::SetAttributes(const U32 attr)
{
	IFXRESULT iResult = IFX_OK;

	m_attr = attr;

	return iResult;
}

IFXRESULT CIFXGlyphCurveToBlock::GetData(F64* pCx1, F64* pCy1, F64* pCx2, F64* pCy2, F64* pAx, F64* pAy, U32* pNumberOfCurveSteps) const
{

	IFXRESULT iResult = IFX_OK;

	if(NULL == pCx1 || NULL == pCy1 || NULL == pCx2
		|| NULL == pAx || NULL == pAy || NULL == pNumberOfCurveSteps)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult)) {
		*pCx1 = m_Cx1;
		*pCy1 = m_Cy1;
		*pCx2 = m_Cx2;
		*pCy2 = m_Cy2;
		*pAx = m_Ax;
		*pAy = m_Ay;
		*pNumberOfCurveSteps = m_uNumberOfCurveSteps;
	}

	return iResult;
}

IFXRESULT CIFXGlyphCurveToBlock::SetData(const F64 fCx1, const F64 fCy1, const F64 fCx2, const F64 fCy2, const F64 fAx,
										 const F64 fAy, const U32 uNumberOfCurveSteps)
{
	IFXRESULT iResult = IFX_OK;

	m_Cx1 = fCx1;
	m_Cy1 = fCy1;
	m_Cx2 = fCx2;
	m_Cy2 = fCy2;
	m_Ax = fAx;
	m_Ay = fAy;
	m_uNumberOfCurveSteps = uNumberOfCurveSteps;
	return iResult;
}

U32 CIFXGlyphCurveToBlock::AddRef(void) {
	return ++m_uRefCount;
}

U32 CIFXGlyphCurveToBlock::Release(void) {
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXGlyphCurveToBlock::QueryInterface( IFXREFIID interfaceId, void** ppInterface ){
	IFXRESULT result  = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXGlyphCurveToBlock )
			*ppInterface = ( IFXGlyphCurveToBlock* ) this;
		else if ( interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXUnknown* ) this;
		else if ( interfaceId == IID_IFXGlyph2DCommands )
			*ppInterface = ( IFXGlyph2DCommands* ) this;

		else
		{
			*ppInterface = NULL;

			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			( ( IFXUnknown* ) *ppInterface )->AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;

}

IFXRESULT IFXAPI_CALLTYPE CIFXCurveToBlock_Factory( IFXREFIID interfaceId,
								   void**    ppInterface )
{
	IFXRESULT result;

	if ( ppInterface )
	{

		CIFXGlyphCurveToBlock *pComponent = new CIFXGlyphCurveToBlock;

		if ( pComponent )
		{

			pComponent->AddRef();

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
