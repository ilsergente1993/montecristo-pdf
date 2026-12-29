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
//
//  CIFXFileReferenceEncoder.cpp
//
//  DESCRIPTION
//
//  NOTES
//
//***************************************************************************

#include "CIFXFileReferenceEncoder.h"
#include "IFXCoreCIDs.h"
#include "IFXBitStreamCompressedX.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXMetaDataX.h"
#include "IFXAutoRelease.h"

U32 CIFXFileReferenceEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXFileReferenceEncoder::Release()
{
	if (1 == m_uRefCount) {
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXFileReferenceEncoder::QueryInterface( IFXREFIID interfaceId, void** ppInterface)
{
	IFXRESULT result  = IFX_OK;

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
			result = IFX_E_UNSUPPORTED;
		}
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

void CIFXFileReferenceEncoder::SetObjectX(IFXUnknown &rObject)
{

	IFXRELEASE(m_pFileReference);

	IFXCHECKX(rObject.QueryInterface(IID_IFXFileReference,(void**)&m_pFileReference));

	return;
}

void CIFXFileReferenceEncoder::InitializeX(IFXCoreServices &rCoreServices)
{

	rCoreServices.AddRef();
	IFXRELEASE(m_pCoreServices);
	m_pCoreServices = &rCoreServices;
}

void CIFXFileReferenceEncoder::EncodeX(IFXString &rName, IFXDataBlockQueueX &rDataBlockQueue, F64 units)
{

	if(NULL == m_pFileReference) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	IFXDECLARELOCAL(IFXBitStreamX,pBitStreamX);
	IFXCHECKX(IFXCreateComponent(CID_IFXBitStreamX,IID_IFXBitStreamX,(void**)&pBitStreamX));
	IFXASSERT(pBitStreamX);

	IFXFileReferenceParams FR;
	m_pFileReference->GetScopeName(FR.ScopeName);
	m_pFileReference->GetFileURLs(FR.FileURLs);
	m_pFileReference->GetObjectFilters(FR.ObjectFilters);
	m_pFileReference->GetCollisionPolicy(FR.CollisionPolicy);
	m_pFileReference->GetWorldAlias(FR.WorldAlias);

	U32 i, n;

	pBitStreamX->WriteIFXStringX(FR.ScopeName);

	pBitStreamX->WriteU32X(0);

	n = FR.FileURLs.GetNumberElements();
	pBitStreamX->WriteU32X(n);

	for (i = 0; i < n; i++)
		pBitStreamX->WriteIFXStringX(FR.FileURLs[i]);

	n = FR.ObjectFilters.GetNumberElements();
	pBitStreamX->WriteU32X(n);

	for (i = 0; i < n; i++) {

		pBitStreamX->WriteU8X(FR.ObjectFilters[i].FilterType);
		switch (FR.ObjectFilters[i].FilterType) {
	  case IFXOBJECTFILTER_NAME:

		  pBitStreamX->WriteIFXStringX(FR.ObjectFilters[i].ObjectNameFilterValue);
		  break;
	  case IFXOBJECTFILTER_TYPE:

		  pBitStreamX->WriteU32X(FR.ObjectFilters[i].ObjectTypeFilterValue);
		  break;
	  default:
		  IFXASSERT(0);
		  break;
		}
	}

	pBitStreamX->WriteU8X(FR.CollisionPolicy);

	pBitStreamX->WriteIFXStringX(FR.WorldAlias);

	IFXDECLARELOCAL(IFXDataBlockX, pDataBlockX);
	pBitStreamX->GetDataBlockX(pDataBlockX);
	IFXASSERT(pDataBlockX);

	pDataBlockX->SetBlockTypeX(BlockType_FileReferenceU3D);

	pDataBlockX->SetPriorityX(0);

	IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
	IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
	pDataBlockX->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
	m_pFileReference->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
	pBlockMD->AppendX(pObjectMD);

	rDataBlockQueue.AppendBlockX(*pDataBlockX);
}

IFXRESULT IFXAPI_CALLTYPE CIFXFileReferenceEncoder_Factory(IFXREFIID interfaceId, void** ppInterface)
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		CIFXFileReferenceEncoder *pComponent = new CIFXFileReferenceEncoder;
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

CIFXFileReferenceEncoder::CIFXFileReferenceEncoder() :
IFXDEFINEMEMBER(m_pCoreServices),
IFXDEFINEMEMBER(m_pFileReference)
{
	m_uRefCount = 0;
}

CIFXFileReferenceEncoder::~CIFXFileReferenceEncoder()
{

}
