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

#ifndef IFXAuthorPointSetAccess_H
#define IFXAuthorPointSetAccess_H

#include "IFXVector4.h"

IFXDEFINE_GUID(IID_IFXAuthorPointSetAccess,
0x1797b5a, 0x7c4f, 0x4d27, 0x98, 0x41, 0x6d, 0x2a, 0x25, 0x6c, 0xa5, 0x80);

class IFXAuthorPointSetAccess
{
public:
	virtual ~IFXAuthorPointSetAccess() {}

	virtual	IFXRESULT IFXAPI SetPositionArray(IFXVector3* pPositions, U32 size) = 0;

	virtual	IFXRESULT IFXAPI SetNormalArray(IFXVector3* pNormals, U32 size) = 0;

	virtual	IFXRESULT IFXAPI SetDiffuseColorArray(IFXVector4* pDiffuseColors, U32 size) = 0;

	virtual	IFXRESULT IFXAPI SetSpecularColorArray(IFXVector4* pSpecularColors, U32 size) = 0;

	virtual	IFXRESULT IFXAPI SetTexCoordArray(IFXVector4* pTexCoors, U32 size) = 0;
};
#endif
