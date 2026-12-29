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

#ifndef IFXLOADMANAGER_H
#define IFXLOADMANAGER_H

#include "IFXCoreServices.h"
#include "IFXReadBuffer.h"
#include "IFXFileReference.h"

typedef enum
{
	IFX_LOAD_STATE_UNLOADED = 0,
	IFX_LOAD_STATE_HEADER_LOADING,
	IFX_LOAD_STATE_HEADER_LOADED,
	IFX_LOAD_STATE_MEDIA_LOADING,
	IFX_LOAD_STATE_MEDIA_LOADED,
	IFX_LOAD_STATE_ERR = -1,
	IFX_LOAD_STATE_UNINITIALIZED = -2
} EIFXLoadState;

typedef enum
{
	IFX_LOAD_ERR_NONE = 0,
	IFX_LOAD_ERR_MEMORY,
	IFX_LOAD_ERR_NETWORK,
	IFX_LOAD_ERR_DEVICE,
	IFX_LOAD_ERR_FILE_NOT_FOUND,
	IFX_LOAD_ERR_BAD_HEADER,
	IFX_LOAD_ERR_OTHER = 99
} EIFXLoadError;

IFXDEFINE_GUID(IID_IFXLoadManager,
0x916782c4, 0xd811, 0x11d3, 0x95, 0x19, 0x0, 0xa0, 0xc9, 0xa, 0xb1, 0x36);

class IFXLoadManager : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Initialize(IFXCoreServices *pCoreServices) = 0;

	virtual IFXRESULT IFXAPI  Load(
								IFXReadBuffer* pReadBuffer,
								const BOOL isAtomicLoad = TRUE,
								const IFXString& rScope = L"",
								const IFXCollisionPolicy collisionPolicy = IFXCOLLISIONPOLICY_REPLACE,
								const U32 loadId = 0) = 0;

	virtual IFXRESULT IFXAPI  Load(
								IFXReadBuffer* pReadBuffer,
								const BOOL isAtomicLoad,
								const IFXString& rScope,
								const IFXCollisionPolicy collisionPolicy,
								const U32 loadId,
								const IFXObjectFilters& rObjectFilters,
								const IFXString& rWorldAlias,
								const BOOL isExternalLoad) = 0;

	virtual IFXRESULT IFXAPI  Cancel() = 0;

	virtual IFXRESULT IFXAPI  Reset() = 0;

	virtual IFXRESULT IFXAPI  GetAggregateLoadState(EIFXLoadState& rLoadState) = 0;

	virtual IFXRESULT IFXAPI  GetAggregateFileSize(U64& rFileSize) = 0;

	virtual IFXRESULT IFXAPI  GetAggregateFileSizeLoaded(U64& rFileSize) = 0;

	virtual IFXRESULT IFXAPI  GetFileSize(U64& rFileSize) = 0;

	virtual IFXRESULT IFXAPI  GetFileSizeLoaded(U64& rFileSize) = 0;

	virtual IFXRESULT IFXAPI  GetSubLoadManagersCount(U32& rCount) = 0;

	virtual IFXRESULT IFXAPI  GetSubLoadManager(U32 index, IFXLoadManager*& rLoadManager) = 0;

	virtual IFXRESULT IFXAPI  GetReadTimeLimit(U32& rReadTimeLimit) = 0;

	virtual IFXRESULT IFXAPI  SetReadTimeLimit(const U32 rReadTimeLimit) = 0;

	virtual IFXRESULT IFXAPI  GetTransferTimeLimit(U32& rTransferTimeLimit) = 0;

	virtual IFXRESULT IFXAPI  SetTransferTimeLimit(const U32 rTransferTimeLimit) = 0;
};

#endif
