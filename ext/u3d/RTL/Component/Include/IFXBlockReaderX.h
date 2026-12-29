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

#ifndef IFXBLOCKREADERX_H__
#define IFXBLOCKREADERX_H__

#include "IFXReadBufferX.h"
#include "IFXCoreServices.h"
#include "IFXDataBlockX.h"

IFXDEFINE_GUID(IID_IFXBlockReaderX,
0x17c0b170, 0x7177, 0x4000, 0x85, 0xe, 0xc9, 0xed, 0x9c, 0xe1, 0x64, 0xda);

class IFXBlockReaderX : public IFXUnknown
{
public:

	virtual void IFXAPI  InitializeX(IFXCoreServices& rCoreServices, IFXReadBufferX& rReadBufferX, U32 uReadPosition = 0) = 0;

	virtual void IFXAPI  ReadBlockX(IFXDataBlockX*& rpDataBlockX, IFXRESULT& rWarningCode) = 0;

	virtual void IFXAPI  GetFileSizeX(U64& rFileSize) = 0;

	virtual void IFXAPI  GetFileSizeLoadedX(U64& rFileSizeLoaded) = 0;

	virtual void IFXAPI  GetFileVersionX(U32& rFileType, U32& rFileVersion) = 0;
};

#endif
