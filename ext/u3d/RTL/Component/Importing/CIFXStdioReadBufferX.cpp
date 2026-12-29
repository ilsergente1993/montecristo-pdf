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
// CIFXStdioReadBufferX.cpp
//
// DESCRIPTION:
// Implementation of the CIFXStdioReadBufferX class which implements the
// IFXReadBuffer, IFXReadBufferX and IFXStdio interfaces.
//
// NOTES:
// This class is intended for use by an exporter.
//*****************************************************************************
#include "CIFXStdioReadBufferX.h"
#include "IFXCheckX.h"
#include "IFXOSLoader.h"
#include <stdlib.h>

IFXRESULT CIFXStdioReadBufferX::Read( U8* pBytes, U64 position, U32 count )
{
	IFXRESULT rc = IFX_OK;

	try
	{

		if(NULL == pBytes) {
			IFXCHECKX(IFX_E_INVALID_POINTER);
		}

		ReadX(pBytes,position,count,rc);

		if(IFX_W_END_OF_FILE == rc) {
			rc = IFX_E_END_OF_FILE;
		}
	}

	catch(IFXException e)
	{
		rc = e.GetIFXResult();
	}

	IFXRETURN(rc);
}

void CIFXStdioReadBufferX::ReadX( U8* pBytes, U64 uPosition, U32 uCount, IFXRESULT& rWarningCode )
{
	rWarningCode = IFX_OK;
	U32 uBytesRead = 0;

	if(NULL == pBytes) {
		IFXCHECKX(IFX_E_INVALID_POINTER);
	} else if (NULL == m_pFile) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	int iReturn = fseek(m_pFile, (U32)uPosition, SEEK_SET);

	if(0 == iReturn) {

		uBytesRead = (U32) fread(pBytes,1,uCount,m_pFile);
	}

	if(0 != iReturn || uCount != uBytesRead) {

		U64 uTotalSize = 0;
		GetTotalSizeX(uTotalSize);

		if(uPosition >= uTotalSize) {
			rWarningCode = IFX_W_END_OF_FILE;
		} else {
			IFXCHECKX(IFX_E_INVALID_FILE);
		}
	}
	return;
}

IFXRESULT CIFXStdioReadBufferX::GetTotalSize( U64* pCount )
{
	IFXRESULT rc = IFX_OK;

	try {

		if (NULL == pCount)
		{
			IFXCHECKX(IFX_E_INVALID_POINTER);
		}

		GetTotalSizeX(*pCount);
	}

	catch(IFXException e) {
		rc = e.GetIFXResult();
	}

	IFXRETURN(rc);
}

void CIFXStdioReadBufferX::GetTotalSizeX( U64& rCount )
{

	if (NULL == m_pFile) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	int iReturn = fseek(m_pFile, 0, SEEK_END);

	long lPosition = ftell(m_pFile);

	if(0 != iReturn || -1 == lPosition) {
		IFXCHECKX(IFX_E_INVALID_FILE);
	}

	rCount = (U64) lPosition;

	return;
}

IFXRESULT CIFXStdioReadBufferX::GetAvailableSize( U64* pCount )
{
	IFXRESULT rc = IFX_OK;

	try {

		if(NULL == pCount) {
			IFXCHECKX(IFX_E_INVALID_POINTER);
		}

		GetAvailableSizeX(*pCount);
	}

	catch (IFXException e) {
		rc = e.GetIFXResult();
	}

	IFXRETURN(rc);
}

void CIFXStdioReadBufferX::GetAvailableSizeX( U64& rCount )
{

	GetTotalSizeX(rCount);
}

IFXRESULT CIFXStdioReadBufferX::Open(const IFXCHAR *pFilename)
{
	IFXRESULT rc = IFX_OK;

	if (NULL != m_pFile)
	{
		rc = fclose(m_pFile);
		m_pFile = NULL;
		if(0 != rc)
			rc = IFX_E_INVALID_FILE;
	}

	if(IFXSUCCESS(rc))
	{
		m_pFile = IFXOSFileOpen( pFilename, L"rb" );
		if(NULL == m_pFile)
			rc = IFX_E_INVALID_FILE;
	}

	IFXRETURN(rc);
}

IFXRESULT CIFXStdioReadBufferX::Close()
{
	IFXRESULT rc = IFX_OK;

	if (NULL != m_pFile) {
		rc = fclose(m_pFile);
		m_pFile = NULL;
		if(0 != rc) {
			rc = IFX_E_INVALID_FILE;
		}
	}

	IFXRETURN(rc);
}

U32 CIFXStdioReadBufferX::AddRef( void )
{
	return ++m_uRefCount;
}

U32 CIFXStdioReadBufferX::Release( void )
{
	if (1 == m_uRefCount) {
		delete this;
		return 0;
	}

	return --m_uRefCount;
}

IFXRESULT CIFXStdioReadBufferX::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if (ppInterface) {
		if (interfaceId == IID_IFXReadBufferX) {
			*ppInterface = ( IFXReadBufferX* ) this;
			this->AddRef();
		} else if ( interfaceId == IID_IFXStdio ) {
			*ppInterface = ( IFXStdio* )this;
			this->AddRef();
		} else if ( interfaceId == IID_IFXReadBuffer ) {
			*ppInterface = ( IFXReadBuffer* )this;
			this->AddRef();
		} else if ( interfaceId == IID_IFXUnknown ) {
			*ppInterface = ( IFXUnknown* )this;
			this->AddRef();
		} else {
			*ppInterface = NULL;
			rc = IFX_E_UNSUPPORTED;
		}
	} else {
		rc = IFX_E_INVALID_POINTER;
	}

	IFXRETURN(rc);
}

IFXRESULT IFXAPI_CALLTYPE CIFXStdioReadBufferX_Factory(IFXREFIID interfaceId, void** ppInterface)
{
	IFXRESULT rc = IFX_OK;

	if(ppInterface) {

		CIFXStdioReadBufferX *pComponent = new CIFXStdioReadBufferX;

		if (pComponent) {

			pComponent->AddRef();

			rc = pComponent->QueryInterface(interfaceId, ppInterface);

			pComponent->Release();
		} else {
			rc = IFX_E_OUT_OF_MEMORY;
		}
	} else {
		rc = IFX_E_INVALID_POINTER;
	}

	IFXRETURN(rc);
}

CIFXStdioReadBufferX::CIFXStdioReadBufferX()
{
	m_uRefCount = 0;
	m_pFile = NULL;
}

CIFXStdioReadBufferX::~CIFXStdioReadBufferX()
{
	if(NULL != m_pFile) {
		fclose(m_pFile);
		m_pFile = NULL;
	}
}
