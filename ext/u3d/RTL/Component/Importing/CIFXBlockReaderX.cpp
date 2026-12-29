//***************************************************************************
//
//  Copyright (c) 1999 - 2006 Intel Corporation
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
#include "CIFXBlockReaderX.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXCoreCIDs.h"
#include "IFXBitStreamX.h"

IFXRESULT IFXAPI_CALLTYPE CIFXBlockReaderX_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_E_UNDEFINED;

	if ( ppInterface ) {

		CIFXBlockReaderX *pComponent	= new CIFXBlockReaderX;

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

void CIFXBlockReaderX::InitializeX(	IFXCoreServices& rCoreServices,
								    IFXReadBufferX& rReadBufferX,
									U32 uReadPosition)
{
	rReadBufferX.AddRef();
	IFXRELEASE(m_pReadBufferX);
	m_pReadBufferX = &rReadBufferX;

	rCoreServices.AddRef();
	IFXRELEASE(m_pCoreServices);
	m_pCoreServices = &rCoreServices;

	m_uReadPosition = 0;
	m_uFileType = 0;
	m_uFileSize = 0;
	m_uDeclarationSize = 0;
	m_uCharEncoding = 0;

	IFXRESULT iWarningCode = IFX_OK;
	if (0 == uReadPosition) {
		CheckFileHeaderX(iWarningCode);
	} else {
		U64 uAvailSize = 0;
		rReadBufferX.GetAvailableSizeX(uAvailSize);
		m_uReadPosition = uReadPosition;
		m_uFileType = BlockType_FileHeaderU3D;
		m_uFileVersion = FileHeader_VersionCurrent;
		m_uFileSize = uAvailSize;
		m_uDeclarationSize = (U32)uAvailSize;
		m_bHasValidFileHeader = TRUE;
	}
}

void CIFXBlockReaderX::GetFileSizeX(U64& rFileSize)
{
	if (NULL == m_pReadBufferX)
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	rFileSize = m_uFileSize;
}

void CIFXBlockReaderX::GetFileSizeLoadedX(U64& rFileSizeLoaded)
{
	if (NULL == m_pReadBufferX)
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	rFileSizeLoaded = m_uReadPosition;
}

void CIFXBlockReaderX::GetFileVersionX(U32& rFileType, U32& rFileVersion)
{
	if (NULL == m_pReadBufferX)
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	rFileType = m_uFileType;
	rFileVersion = m_uFileVersion;
}

void CIFXBlockReaderX::CheckFileHeaderX(IFXRESULT& rWarningCode)
{
	U32 uFileType = 0, uDataSize = 0, uMetaDataSize = 0, uHeaderSize = 8;
	rWarningCode = IFX_OK;

	if (FALSE == m_bHasValidFileHeader) {

		if (NULL != m_pReadBufferX) {

			m_pReadBufferX->ReadX((U8*)&uFileType, 0, 4, rWarningCode);
			SWAP32_IF_BIGENDIAN(uFileType);
			m_pReadBufferX->ReadX((U8*)&uDataSize, 4, 4, rWarningCode);
			SWAP32_IF_BIGENDIAN(uDataSize);

			if (BlockType_FileHeaderU3D == uFileType) {
				m_pReadBufferX->ReadX((U8*)&uMetaDataSize, 8, 4, rWarningCode);
				SWAP32_IF_BIGENDIAN(uMetaDataSize);
				uHeaderSize = 12;
			} else
				IFXCHECKX(IFX_E_INVALID_FILE);

			if (uDataSize < 24 || uDataSize > (16u << 20) || uMetaDataSize > (16u << 20))
				IFXCHECKX(IFX_E_INVALID_FILE);

			uDataSize = (((uDataSize - 1) >> 2) + 1) << 2;
			uMetaDataSize = (((uMetaDataSize - 1) >> 2) + 1) << 2;

			IFXASSERT(m_FirstBlock == NULL);
			m_FirstBlock = new U8[uHeaderSize + uDataSize + uMetaDataSize];
			if (NULL == m_FirstBlock)
				IFXCHECKX(IFX_E_OUT_OF_MEMORY);

			memcpy(m_FirstBlock, &uFileType, 4);
			memcpy(m_FirstBlock+4, &uDataSize, 4);
			if (BlockType_FileHeaderU3D == uFileType)
				memcpy(m_FirstBlock+8, &uMetaDataSize, 4);
		} else {
			IFXCHECKX(IFX_E_NOT_INITIALIZED);
		}
		m_uFileType = uFileType;

		if (IFX_OK == rWarningCode) {

			m_pReadBufferX->ReadX(m_FirstBlock + uHeaderSize, uHeaderSize, uDataSize + uMetaDataSize, rWarningCode);

			if (BlockType_FileHeaderU3D == uFileType) {
				m_bHasValidFileHeader = TRUE;
				memcpy(&m_uFileVersion, m_FirstBlock + uHeaderSize + 0, 4);
				memcpy(&m_uDeclarationSize, m_FirstBlock + uHeaderSize + 8, 4);
				memcpy(&m_uFileSize, m_FirstBlock + uHeaderSize + 12, 8);
				memcpy(&m_uCharEncoding, m_FirstBlock + uHeaderSize + 20, 4);

				if (m_pReadBufferX) {
					U64 uActualAvailable = 0;
					try {
						m_pReadBufferX->GetAvailableSizeX(uActualAvailable);

						if (uActualAvailable > 0 && uActualAvailable != m_uFileSize)
							m_uFileSize = uActualAvailable;
					} catch (...) {

					}
				}
			} else {
				IFXCHECKX(IFX_E_INVALID_FILE);
			}
		}

	}

	return;
}

void CIFXBlockReaderX::ReadBlockX(IFXDataBlockX*&  rpDataBlockX, IFXRESULT& rWarningCode)
{
	const int BUFFERSZZ	= 3;
	int BUFFERSZ		= 2;
	const int TYPEINDEX = 0;
	const int SIZEINDEX = 1;
	const int METAINDEX	= 2;

	IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
	U32 pInfoBuffer[BUFFERSZZ];
    U64 uTmpReadPosition = m_uReadPosition;
	U8* pData = NULL;

	CheckFileHeaderX(rWarningCode);
	if (BlockType_FileHeaderU3D == m_uFileType)
		BUFFERSZ++;

	IFXCHECKX(IFXCreateComponent(CID_IFXDataBlockX, IID_IFXDataBlockX, (void**)&pDataBlockX));

	if (IFX_OK == rWarningCode) {

		if(m_uReadPosition >= m_uFileSize) {
			rWarningCode = IFX_W_END_OF_FILE;
		}
	}

	if (IFX_OK == rWarningCode) {

		if (0 != m_uReadPosition)
		{
			m_pReadBufferX->ReadX( (U8*)pInfoBuffer, m_uReadPosition, sizeof(U32) * BUFFERSZ , rWarningCode);
			SWAP32_IF_BIGENDIAN(pInfoBuffer[TYPEINDEX]);
			SWAP32_IF_BIGENDIAN(pInfoBuffer[SIZEINDEX]);
			SWAP32_IF_BIGENDIAN(pInfoBuffer[METAINDEX]);
		}
		else
			memcpy(pInfoBuffer, m_FirstBlock, sizeof(U32) * BUFFERSZ);
        uTmpReadPosition += sizeof(U32) * BUFFERSZ;
	}

	if (IFX_OK == rWarningCode) {

		U64 uMetaSize = (BlockType_FileHeaderU3D == m_uFileType) ? pInfoBuffer[METAINDEX] : 0;
		if ( (U64)pInfoBuffer[SIZEINDEX] + uMetaSize + uTmpReadPosition > m_uFileSize ) {
			IFXASSERT(0);
			rWarningCode = IFX_W_END_OF_FILE;
		}
	}

	if ((IFX_OK == rWarningCode) && (pInfoBuffer[SIZEINDEX] != 0)) {

		pDataBlockX->SetBlockTypeX( pInfoBuffer[TYPEINDEX] );
		pDataBlockX->SetSizeX( pInfoBuffer[SIZEINDEX] );

		pDataBlockX->GetPointerX( pData );

		if (0 != m_uReadPosition)
			m_pReadBufferX->ReadX(pData, uTmpReadPosition, pInfoBuffer[SIZEINDEX], rWarningCode);
		else
			memcpy(pData, m_FirstBlock + uTmpReadPosition, pInfoBuffer[SIZEINDEX]);
		uTmpReadPosition += pInfoBuffer[SIZEINDEX];

		U32 pad = ((U32)uTmpReadPosition & 3), tmp;
		if ((0 != m_uReadPosition) && pad) {
			m_pReadBufferX->ReadX((U8*)&tmp, uTmpReadPosition, 4-pad, rWarningCode);
			uTmpReadPosition += 4-pad;
		}
	}

	if ((IFX_OK == rWarningCode) && (BlockType_FileHeaderU3D == m_uFileType) && (pInfoBuffer[METAINDEX] != 0)) {
		IFXDECLARELOCAL(IFXMetaDataX, pBlockMetaData);
		IFXDECLARELOCAL(IFXDataBlockX, pMetaDataBlockX);
		IFXDECLARELOCAL(IFXBitStreamX, pMetaDataBS);
		U8* pMetaData = NULL;

		IFXCHECKX(pDataBlockX->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMetaData));
		IFXCHECKX(IFXCreateComponent(CID_IFXDataBlockX, IID_IFXDataBlockX, (void**)&pMetaDataBlockX));
		IFXCHECKX(IFXCreateComponent(CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pMetaDataBS));

		pMetaDataBlockX->SetSizeX(pInfoBuffer[METAINDEX]);
		pMetaDataBlockX->GetPointerX(pMetaData);

		if (0 != m_uReadPosition)
			m_pReadBufferX->ReadX(pMetaData, uTmpReadPosition, pInfoBuffer[METAINDEX], rWarningCode);
		else
			memcpy(pMetaData, m_FirstBlock + uTmpReadPosition, pInfoBuffer[METAINDEX]);
		uTmpReadPosition += pInfoBuffer[METAINDEX];

		U32 pad = ((U32)uTmpReadPosition & 3), tmp;
		if ((0 != m_uReadPosition) && pad) {
			m_pReadBufferX->ReadX((U8*)&tmp, uTmpReadPosition, 4-pad, rWarningCode);
			uTmpReadPosition += 4-pad;
		}

		pMetaDataBS->SetDataBlockX(*pMetaDataBlockX);

		U32 uCountMD = 0;
		pMetaDataBS->ReadU32X(uCountMD);

		U32 i;
		for ( i = 0; i < uCountMD; i++) {
			IFXMetaDataAttribute eAttributes;
			IFXString sKey;
			IFXString sValue;
			U32 uValueSize = 0;
			U8* bValue = NULL;

			pMetaDataBS->ReadU32X((U32&)eAttributes);
			pMetaDataBS->ReadIFXStringX(sKey);

			if (eAttributes & IFXMETADATAATTRIBUTE_BINARY) {
				pMetaDataBS->ReadU32X(uValueSize);

				if (uValueSize > pInfoBuffer[METAINDEX])
					IFXCHECKX(IFX_E_INVALID_FILE);
				bValue = new U8[uValueSize];
				U32 i;
				for ( i = 0; i < uValueSize; i++)
					pMetaDataBS->ReadU8X(bValue[i]);
				pBlockMetaData->SetBinaryValueX(sKey, uValueSize, bValue);
				delete bValue;
			} else {
				pMetaDataBS->ReadIFXStringX(sValue);
				pBlockMetaData->SetStringValueX(sKey, sValue);
			}
			U32 uIndex = 0;
			pBlockMetaData->GetIndex(sKey, uIndex);
			pBlockMetaData->SetAttributeX(uIndex, eAttributes);
		}
		if (0 == m_uReadPosition) {
			IFXDECLARELOCAL(IFXMetaDataX, pCoreServicesMD);
			IFXCHECKX(m_pCoreServices->QueryInterface(IID_IFXMetaDataX, (void**)&pCoreServicesMD));
			pCoreServicesMD->AppendX(pBlockMetaData);
			IFXRELEASE(m_pCoreServices);
		}
	}

	if (IFX_OK == rWarningCode) {

		pDataBlockX->AddRef();
		IFXRELEASE(rpDataBlockX);
		rpDataBlockX = pDataBlockX;

		m_uReadPosition = uTmpReadPosition;
	}

	return;
}

U32 CIFXBlockReaderX::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXBlockReaderX::Release()
{
	if ( 1 == m_uRefCount  ) {
		delete this;

		return 0;
	}

	return --m_uRefCount;
}

IFXRESULT CIFXBlockReaderX::QueryInterface( IFXREFIID	interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		if ( interfaceId == IID_IFXBlockReaderX )
		{
			*ppInterface = ( IFXBlockReaderX* ) this;
			AddRef();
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

CIFXBlockReaderX::CIFXBlockReaderX() :
	IFXDEFINEMEMBER(m_pReadBufferX),
	IFXDEFINEMEMBER(m_pCoreServices)
{
	m_uRefCount		= 0;
	m_uReadPosition = 0;
	m_bHasValidFileHeader = FALSE;
	m_FirstBlock = NULL;
}

CIFXBlockReaderX::~CIFXBlockReaderX()
{
	if (m_FirstBlock != NULL) {
		delete m_FirstBlock;
		m_FirstBlock = NULL;
	}
}
