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

#ifndef IFXRENDERABLE_H
#define IFXRENDERABLE_H

#include "IFXUnknown.h"
#include "IFXVector4.h"

#include "IFXShaderList.h"

IFXDEFINE_GUID(IID_IFXRenderable,
0xF13F15B8, 0x302E, 0x47EA, 0x9A, 0x73, 0x97, 0xE9, 0x76, 0xAB, 0xC2, 0x53);

class IFXRenderable : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI TransferData(
								IFXRenderable& rSrcRenderable,
								BOOL isCopyElements,
								BOOL isCopyShaders ) = 0;

	virtual BOOL IFXAPI GetEnabled( void )=0;

	virtual IFXRESULT IFXAPI SetEnabled( BOOL isEnabled )=0;

	virtual const IFXIID& IFXAPI GetElementType( void )=0;

	virtual U32 IFXAPI GetNumElements( void )=0;

	virtual IFXRESULT IFXAPI GetElementShaderList(
										U32  index,
										IFXShaderList** ppOutShaderList) = 0;

	virtual IFXRESULT IFXAPI SetElementShaderList(
										U32 index,
										IFXShaderList* pInShaderList) = 0;

	virtual const IFXVector4& IFXAPI CalcBoundingSphere() = 0;

	virtual IFXRESULT IFXAPI GetShaderDataArray(IFXShaderList*** pppShaderArray) = 0;
};

#endif
