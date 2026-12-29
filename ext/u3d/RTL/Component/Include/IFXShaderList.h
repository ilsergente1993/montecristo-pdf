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

#ifndef __IFXSHADERLIST_H__
#define __IFXSHADERLIST_H__

#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXShaderList,
0xFEF98CBD, 0x6D18, 0x4C7E, 0xA6, 0xC0, 0xB5, 0xA8, 0x13, 0x7D, 0xB0, 0x61);

#define  IFXSHADERLIST_CLEAR_ENTRY   (U32)-1
#define  IFXSHADERLIST_DEFAULT_VALUE (U32)-1
#define  IFXSHADERLIST_HARD_END (U32)-2

class IFXShaderList : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Allocate(U32 in_Size, U32 DefaultValue = 0) = 0;

	virtual IFXRESULT IFXAPI  Copy(IFXShaderList* in_pSrc) = 0;

	virtual IFXRESULT IFXAPI  Overlay(IFXShaderList* in_pSource) = 0;

	virtual IFXRESULT IFXAPI  Equals(IFXShaderList* in_pSource) = 0;

	virtual U32 IFXAPI  GetNumShaders()  = 0;

	virtual IFXRESULT IFXAPI  SetNumShaders(U32 in_Size)  = 0;

	virtual U32 IFXAPI  GetNumActualShaders()  = 0;

	virtual IFXRESULT IFXAPI  SetShader(U32 in_Idx, U32 in_Shader) = 0;

	virtual IFXRESULT IFXAPI  GetShader(U32 in_Idx, U32* out_pShader) = 0;
};

#endif
