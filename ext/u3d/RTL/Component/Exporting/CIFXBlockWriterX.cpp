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

#include <memory.h>
#include "CIFXBlockWriterX.h"
#include "IFXBitStreamX.h"
#include "IFXCoreCIDs.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"

IFXRESULT IFXAPI_CALLTYPE CIFXBlockWriterX_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_E_UNDEFINED;

	if ( ppInterface ) {

		CIFXBlockWriterX *pComponent = new CIFXBlockWriterX;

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

	return rc;
}

void CIFXBlockWriterX::InitializeX(		IFXCoreServices& rCoreServices,
										IFXWriteBufferX& rWriteBufferX,
										U32 uWritePosition)
{

	if (NULL != m_pWriteBufferX)
		IFXCHECKX(IFX_E_ALREADY_INITIALIZED);

	rWriteBufferX.AddRef();
	m_pWriteBufferX = &rWriteBufferX;
	m_uWritePosition = uWritePosition;
	m_uMaxPriority = 0;
	m_bWithoutFileHeader = (uWritePosition != 0);

	if (!m_bWithoutFileHeader) {

		IFXDECLARELOCAL(IFXBitStreamX, pHeaderBS);
		IFXCHECKX(IFXCreateComponent(CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pHeaderBS));

		IFXDECLARELOCAL(IFXDataBlockX, pHeaderDataBlock);
		pHeaderBS->WriteU32X(FileHeader_VersionCurrent);
		U32 uProfile = 0;
		IFXCHECKX(rCoreServices.GetProfile(uProfile));
		pHeaderBS->WriteU32X(uProfile);
		pHeaderBS->WriteU32X(0);
		pHeaderBS->WriteU64X(0);
		pHeaderBS->WriteU32X(MIB_UTF8);
		if( uProfile & IFXPROFILE_UNITSSCALE )
		{
			F64 units;
			rCoreServices.GetUnits(units);
			pHeaderBS->WriteF64X(units);
		}
		pHeaderBS->GetDataBlockX(pHeaderDataBlock);
		pHeaderDataBlock->SetBlockTypeX(BlockType_FileHeaderU3D);

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pCoreServicesMD);
		IFXCHECKX(pHeaderDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD));
		IFXCHECKX(rCoreServices.QueryInterface(IID_IFXMetaDataX, (void**)&pCoreServicesMD));
		pBlockMD->AppendX(pCoreServicesMD);

		WriteBlockX(*pHeaderDataBlock);
	}
}

void CIFXBlockWriterX::WriteBlockX(IFXDataBlockX& rDataBlockX)
{
	const U32 BUFFERSZ  = 3;
	const U32 TYPEINDEX = 0;
	const U32 SIZEINDEX = 1;
	const U32 METAINDEX	= 2;

	U32 pInfoBuffer[BUFFERSZ] = {0, 0, 0};
	U8* pData = NULL;
	U8 pPadBuffer[4] = {0, 0, 0, 0};
	U32 uPadCount;

	U32				uHeaderSize = 0;
	IFXDECLARELOCAL(IFXBitStreamX, pHeaderBS);
	U32				uMetaDataSize = 0;
	IFXDECLARELOCAL(IFXBitStreamX, pMetaDataBS);
	U8*				pHeaderData = NULL;
	IFXDECLARELOCAL(IFXDataBlockX, pHeaderDataBlock);
	U8*				pMetaData = NULL;
	IFXDECLARELOCAL(IFXDataBlockX, pMetaDataBlock);

	if (NULL == m_pWriteBufferX)
		IFXCHECKX(IFX_E_NOT_INITIALIZED);

	rDataBlockX.GetBlockTypeX(*(pInfoBuffer+TYPEINDEX));
	rDataBlockX.GetSizeX(*(pInfoBuffer+SIZEINDEX));
	rDataBlockX.GetPointerX(pData);

	IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
	IFXCHECKX(rDataBlockX.QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD));
	IFXCHECKX(IFXCreateComponent(CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pMetaDataBS));
	U32 uIndex = 0, uCountMD = 0, uWritableCountMD = 0;
	pBlockMD->GetCountX(uCountMD);

	if (uCountMD != 0) {
		pMetaDataBS->WriteU32X(uCountMD);

		for (uIndex = 0; uIndex < uCountMD; uIndex++) {
			BOOL bPersistence;

			pBlockMD->GetPersistenceX(uIndex, bPersistence);
			if (FALSE == bPersistence) continue;

			IFXMetaDataAttribute eAttributes;
			IFXString sKey;
			U32 bValueSize = 0;
			U8* bValue = NULL;

			pBlockMD->GetAttributeX(uIndex, eAttributes);
			pMetaDataBS->WriteU32X(eAttributes);

			pBlockMD->GetEncodedKeyX(uIndex, sKey);
			pMetaDataBS->WriteIFXStringX(sKey);

			if (eAttributes & IFXMETADATAATTRIBUTE_BINARY) {

				pBlockMD->GetBinarySizeX(uIndex, bValueSize);
				bValue = new U8[bValueSize];
				pBlockMD->GetBinaryX(uIndex, bValue);
				pMetaDataBS->WriteU32X(bValueSize);
				U32 i;
				for ( i = 0; i < bValueSize; i++)
					pMetaDataBS->WriteU8X(bValue[i]);
				delete [] bValue;
			} else {
				IFXString sValue;

				pBlockMD->GetStringX(uIndex, sValue);
				pMetaDataBS->WriteIFXStringX(sValue);
			}

			uWritableCountMD++;
		}

		pMetaDataBS->GetDataBlockX(pMetaDataBlock);
		pMetaDataBlock->GetPointerX(pMetaData);
		pMetaDataBlock->GetSizeX(uMetaDataSize);

		SWAP64_IF_BIGENDIAN(uWritableCountMD);
		memcpy(pMetaData, &uWritableCountMD, sizeof(U32));
		pInfoBuffer[METAINDEX] = uMetaDataSize;
	}

	IFXCHECKX(IFXCreateComponent(CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pHeaderBS));

	pHeaderBS->WriteU32X(pInfoBuffer[TYPEINDEX]);
	pHeaderBS->WriteU32X(pInfoBuffer[SIZEINDEX]);
	pHeaderBS->WriteU32X(pInfoBuffer[METAINDEX]);
	pHeaderBS->GetDataBlockX(pHeaderDataBlock);
	pHeaderDataBlock->GetPointerX(pHeaderData);
	pHeaderDataBlock->GetSizeX(uHeaderSize);

	m_pWriteBufferX->WriteX(pHeaderData, m_uWritePosition, uHeaderSize);
	m_uWritePosition += uHeaderSize;

	if (pInfoBuffer[SIZEINDEX] != 0) {
		m_pWriteBufferX->WriteX(pData, m_uWritePosition, pInfoBuffer[SIZEINDEX]);
		m_uWritePosition += pInfoBuffer[SIZEINDEX];
	}

	uPadCount = ((~(pInfoBuffer[SIZEINDEX])) + 1) & 3;
	if (uPadCount > 0)
	{
		m_pWriteBufferX->WriteX(pPadBuffer, m_uWritePosition, uPadCount);
		m_uWritePosition += uPadCount;
	}

	if (pInfoBuffer[METAINDEX] != 0) {
		m_pWriteBufferX->WriteX(pMetaData, m_uWritePosition, pInfoBuffer[METAINDEX]);
		m_uWritePosition += pInfoBuffer[METAINDEX];
	}

	uPadCount = ((~(pInfoBuffer[METAINDEX])) + 1) & 3;
	if (uPadCount > 0)
	{
		m_pWriteBufferX->WriteX(pPadBuffer, m_uWritePosition, uPadCount);
		m_uWritePosition += uPadCount;
	}

	if (!m_bWithoutFileHeader) {

		SWAP64_IF_BIGENDIAN(m_uWritePosition);
		m_pWriteBufferX->WriteX((U8*)&m_uWritePosition, 24, 8);
		SWAP64_IF_BIGENDIAN(m_uWritePosition);

		U32 uPriority = rDataBlockX.GetPriorityX();
		if ((uPriority > 0) && (m_uMaxPriority == 0))
		{
			U32 uDeclarationSize = static_cast<U32>(m_uWritePosition);
			SWAP32_IF_BIGENDIAN(uDeclarationSize);
			m_pWriteBufferX->WriteX((U8*)&uDeclarationSize, 20, 4);
		}
		if (m_uMaxPriority < uPriority)
			m_uMaxPriority = uPriority;
	}
}

U32 CIFXBlockWriterX::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXBlockWriterX::Release()
{
	if ( 1 == m_uRefCount ) {
		delete this;

		return 0;
	}

	return --m_uRefCount;
}

IFXRESULT CIFXBlockWriterX::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		if ( interfaceId == IID_IFXBlockWriterX ) {
			*ppInterface = ( IFXBlockWriterX* ) this;
			this->AddRef();
		}
		else if ( interfaceId == IID_IFXUnknown )
		{
			*ppInterface = ( IFXUnknown* ) this;
			this->AddRef();
		} else {
			*ppInterface = NULL;
			rc = IFX_E_UNSUPPORTED;
		}
	} else {
		rc = IFX_E_INVALID_POINTER;
	}

	return rc;
}

CIFXBlockWriterX::CIFXBlockWriterX() :
	IFXDEFINEMEMBER(m_pWriteBufferX)
{
	m_uRefCount	= 0;
	m_uWritePosition = 0;
	m_uMaxPriority = 0;
	m_bWithoutFileHeader = FALSE;
}

CIFXBlockWriterX::~CIFXBlockWriterX()
{
}
