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
//
//  CIFXDataBlockX.cpp
//
//  DESCRIPTION:
//    Implementation for CIFXDataBlockX class.
//    The CIFXDataBlockX implements the IFXDataBlock and IFXDataBlockX
//    interfaces which are used to store a data block that has been read.
//
//*****************************************************************************

#include "CIFXDataBlockX.h"
#include "IFXCheckX.h"
#include "IFXCoreCIDs.h"
#include "IFXCOM.h"
#include <memory.h>

const U32 CIFXDataBlockX::IFXDATABLOCK_DEFAULT_PRIORITY = 256;
const U32 CIFXDataBlockX::IFXDATABLOCK_INITIAL_SIZE = 4096;
const U32 CIFXDataBlockX::IFXDATABLOCK_GROW_SIZE = 4096;

IFXRESULT CIFXDataBlockX::SetSize( U32 count )
{
  IFXRESULT rc = IFX_OK;

  try {
    SetSizeX(count);
  }

  catch(IFXException e) {
    rc = e.GetIFXResult();
  }

  IFXRETURN(rc);
}

void CIFXDataBlockX::SetSizeX( U32 count )
{

  if(count > m_uBufferSize) {
    SetSizeActualX(count);
  }

  m_uCurrentSize = count;
}

IFXRESULT CIFXDataBlockX::GetSize( U32* pCount )
{
  IFXRESULT rc = IFX_OK;

  try {
    GetSizeX(*pCount);
  }

  catch(IFXException e) {
    rc = e.GetIFXResult();
  }

  IFXRETURN(rc);
}

void CIFXDataBlockX::GetSizeX( U32& rCount )
{
  rCount = m_uCurrentSize;
}

IFXRESULT CIFXDataBlockX::GetTotalSize( U64* pCount )
{
  IFXRESULT rc = IFX_OK;

  try {
    if(NULL == pCount) {
      IFXCHECKX(IFX_E_INVALID_POINTER);
    }
    GetTotalSizeX(*pCount);
  }

  catch(IFXException e) {
    rc = e.GetIFXResult();
  }

  IFXRETURN(rc);
}

void CIFXDataBlockX::GetTotalSizeX( U64& rCount )
{
  IFXCHECKX(IFX_E_UNSUPPORTED);
}

IFXRESULT CIFXDataBlockX::GetAvailableSize( U64* pCount )
{
  IFXRESULT rc = IFX_OK;

  try {
    if(NULL == pCount) {
      IFXCHECKX(IFX_E_INVALID_POINTER);
    }
    GetAvailableSizeX(*pCount);
  }

  catch(IFXException e) {
    rc = e.GetIFXResult();
  }

  IFXRETURN(rc);
}

void CIFXDataBlockX::GetAvailableSizeX( U64& ruCount )
{
  ruCount = m_uCurrentSize;
}

IFXRESULT CIFXDataBlockX::SetBlockType( U32 BlockType )
{
  IFXRESULT rc = IFX_OK;

  try {
    SetBlockTypeX(BlockType);
  }

  catch(IFXException e) {
    rc = e.GetIFXResult();
  }

  IFXRETURN(rc);
}

void CIFXDataBlockX::SetBlockTypeX( U32 BlockType )
{
  m_uBlockType = BlockType;
}

IFXRESULT CIFXDataBlockX::GetBlockType( U32* pBlockType )
{
  IFXRESULT rc = IFX_OK;

  try {
    if(NULL == pBlockType) {
      IFXCHECKX(IFX_E_INVALID_POINTER);
    }
    GetBlockTypeX(*pBlockType);
  }

  catch(IFXException e) {
    rc = e.GetIFXResult();
  }

  IFXRETURN(rc);
}

void CIFXDataBlockX::GetBlockTypeX( U32& rBlockType )
{
  rBlockType = m_uBlockType;
}

IFXRESULT CIFXDataBlockX::GetPointer( U8** ppData )
{
  IFXRESULT rc = IFX_OK;

  try {
    if(NULL == ppData) {
      IFXCHECKX(IFX_E_INVALID_POINTER);
    }
    GetPointerX(*ppData);
  }

  catch(IFXException e) {
    rc = e.GetIFXResult();
  }

  IFXRETURN(rc);
}

void CIFXDataBlockX::GetPointerX( U8*& rpData )
{
  rpData = m_pData;
}

IFXRESULT CIFXDataBlockX::Read( U8* pBytes, U64 position, U32 count )
{
  IFXRESULT rc = IFX_OK;

  try {
    ReadX(pBytes,position,count,rc);
  }

  catch(IFXException e) {
    rc = e.GetIFXResult();
  }

  IFXRETURN(rc);
}

void CIFXDataBlockX::ReadX( U8* pBytes, U64 uPosition, U32 uCount, IFXRESULT& rWarningCode )
{
  rWarningCode = IFX_OK;

  if(NULL == pBytes) {
    IFXCHECKX(IFX_E_INVALID_POINTER);
  }

  U32 needSize = (U32)uPosition + uCount;
  if (needSize > m_uCurrentSize) {
    rWarningCode = IFX_W_DATA_NOT_AVAILABLE;
  } else {
    memcpy(pBytes, m_pData + uPosition, uCount);
  }

  return;
}

IFXRESULT CIFXDataBlockX::Write( U8* pBytes, U64 position, U32 count )
{
  IFXRESULT rc = IFX_OK;

  try {
    WriteX( pBytes,position,count);
  }

  catch(IFXException e) {
    rc = e.GetIFXResult();
  }

  IFXRETURN(rc);
}

void CIFXDataBlockX::WriteX( U8* pBytes, U64 position, U32 count )
{
  if(NULL == pBytes) {
    IFXCHECKX(IFX_E_INVALID_POINTER);
  }

  U32 needSize = (U32)position + count;

  if (needSize > m_uBufferSize) {

    U32 newSize = 0;
    if (m_uBufferSize == 0) {
      newSize = needSize + IFXDATABLOCK_INITIAL_SIZE;
    } else {
      newSize = needSize + IFXDATABLOCK_GROW_SIZE;
    }

    SetSizeActualX(newSize);
  }

  memcpy(m_pData + position, pBytes, count);

  if ((U32)position + count > m_uCurrentSize) {
    m_uCurrentSize = (U32)position + count;
  }

  return;
}

U32
CIFXDataBlockX::AddRef()
{
  return ++m_uRefCount;
}

U32
CIFXDataBlockX::Release()
{
  if ( 1 == m_uRefCount )
  {
    delete this;

    return 0;
  }

  return --m_uRefCount;
}

IFXRESULT CIFXDataBlockX::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
  IFXRESULT rc = IFX_OK;

  if ( ppInterface )
  {
	if ( IID_IFXUnknown == interfaceId ) {
	  *ppInterface = ( IFXUnknown* ) this;
	  this->AddRef();
	}

	else if ( IID_IFXDataBlock == interfaceId  )
    {
      *ppInterface = ( IFXDataBlock* ) this;
      this->AddRef();
    }

    else if( IID_IFXReadBuffer == interfaceId )
    {
      *ppInterface = ( IFXReadBuffer* ) this;
      this->AddRef();
    }

    else if ( IID_IFXWriteBuffer == interfaceId )
    {
      *ppInterface = ( IFXWriteBuffer* ) this;
      this->AddRef();
    }

    else if ( IID_IFXDataBlockX == interfaceId )
    {
      *ppInterface = ( IFXDataBlockX* ) this;
      this->AddRef();
    }

    else if( IID_IFXReadBufferX == interfaceId )
    {
      *ppInterface = ( IFXReadBufferX* ) this;
      this->AddRef();
    }

    else if ( IID_IFXWriteBufferX == interfaceId )
    {
      *ppInterface = ( IFXWriteBufferX* ) this;
      this->AddRef();
    }

    else if ( IID_IFXMetaDataX == interfaceId )
    {
      *ppInterface = ( IFXMetaDataX* ) this;
      this->AddRef();
    }

    else
    {
      *ppInterface = NULL;
      rc = IFX_E_UNSUPPORTED;
    }
  }

  else
  {
    rc = IFX_E_INVALID_POINTER;
  }

  IFXRETURN(rc);
}

IFXRESULT IFXAPI_CALLTYPE CIFXDataBlockX_Factory( IFXREFIID interfaceId, void** ppInterface )
{
  IFXRESULT rc = IFX_OK;

  if ( ppInterface )
  {

    CIFXDataBlockX  *pComponent = new CIFXDataBlockX;

    if ( pComponent )
    {

      pComponent->AddRef();

      rc = pComponent->QueryInterface( interfaceId, ppInterface );

      pComponent->Release();
    }

    else
    {
      rc = IFX_E_OUT_OF_MEMORY;
    }
  }

  else
  {
    rc = IFX_E_INVALID_POINTER;
  }

  return rc;
}

CIFXDataBlockX::CIFXDataBlockX()
{
  m_uRefCount   = 0;
  m_uCurrentSize  = 0;
  m_uBufferSize = 0;
  m_uBlockType  = 0x0;
  m_pData     = NULL;

  m_uPriority      = IFXDATABLOCK_DEFAULT_PRIORITY;

  m_pMetaData = NULL;
  IFXCHECKX(IFXCreateComponent(CID_IFXMetaDataX, IID_IFXMetaDataX, (void**)&m_pMetaData));
}

CIFXDataBlockX::~CIFXDataBlockX()
{
  if( m_pData ) {
    delete [] m_pData;
    m_pData = NULL;
  }
  IFXRELEASE(m_pMetaData);
  m_pMetaData = NULL;
}

void CIFXDataBlockX::SetSizeActualX(U32 count)
{

  if(count > m_uBufferSize) {

    U8 *pNewData = NULL;
    pNewData = new U8[count];

    if(NULL == pNewData) {
      IFXCHECKX(IFX_E_OUT_OF_MEMORY);
    }

    memset(pNewData, 0, count );

    if ( m_pData ) {
      memcpy(pNewData,m_pData,m_uBufferSize);

      IFXDELETE_ARRAY(m_pData);
    }

    m_pData = pNewData;
    m_uBufferSize = count;
  }
}
