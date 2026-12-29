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

#ifndef __IFXNameMap_H__
#define __IFXNameMap_H__

#include "IFXUnknown.h"
#include "IFXFileReference.h"

IFXDEFINE_GUID(IID_IFXNameMap,
0x11b4728c, 0x4d64, 0x480b, 0x88, 0x49, 0x68, 0x33, 0x4d, 0x3c, 0xe9, 0x28);

class IFXNameMap : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Initialize(U32 palettesNum) = 0;

	virtual IFXRESULT IFXAPI  GenerateScopeId(U32& rScopeId) = 0;

	virtual IFXRESULT IFXAPI  NewScope(
						U32 scopeId,
						IFXCollisionPolicy policy = IFXCOLLISIONPOLICY_POSTMANGLE) = 0;

	virtual IFXRESULT IFXAPI  DeleteScope(U32 scopeId) = 0;

	virtual IFXRESULT IFXAPI  SetPrefix(U32 scopeId, const IFXString& rPrefix) = 0;

	virtual IFXRESULT IFXAPI  SetCollisionPolicy(U32 scopeId, IFXCollisionPolicy policy) = 0;

	virtual IFXRESULT IFXAPI  GetWorldAlias(U32 scopeId, IFXString& rWorldAlias) = 0;

	virtual IFXRESULT IFXAPI  SetWorldAlias(U32 scopeId, const IFXString& rWorldAlias) = 0;

	virtual IFXRESULT IFXAPI  GetProfile(U32 scopeId, U32& rProfile) = 0;

	virtual IFXRESULT IFXAPI  SetProfile(U32 scopeId, const U32 profile) = 0;

	virtual IFXRESULT IFXAPI  GetUnits(U32 scopeId, F64& rUnits) = 0;

	virtual IFXRESULT IFXAPI  SetUnits(U32 scopeId, const F64 units) = 0;

	virtual IFXRESULT IFXAPI  Reserve(U32 paletteId, const IFXString& rName) = 0;

	virtual BOOL IFXAPI  IsExist(U32 scopeId, U32 paletteId, const IFXString& rName) = 0;

	virtual IFXRESULT IFXAPI  AddCustom(U32 scopeId, U32 paletteId, const IFXString& rOldName, const IFXString& rNewName) = 0;

	virtual IFXRESULT IFXAPI  Map(U32 scopeId, U32 paletteId, IFXString& rName) = 0;

	virtual IFXRESULT IFXAPI  Unmap(U32 scopeId, U32 paletteId, const IFXString& rName) = 0;
};

#endif
