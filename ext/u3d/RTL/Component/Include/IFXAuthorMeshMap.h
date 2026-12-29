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

#ifndef __IFXAuthorMeshMap_H__
#define __IFXAuthorMeshMap_H__

#include "IFXDataTypes.h"
#include "IFXResult.h"
#include "IFXAuthorMesh.h"

IFXDEFINE_GUID(IID_IFXAuthorMeshMap,
0x6103473b, 0xe29d, 0x4f30, 0xbc, 0xaa, 0x5a, 0xbc, 0xc2, 0x4c, 0x78, 0x7a);

#define IFX_NULL_INDEX32 0xffffffff

class IFXAuthorMeshMap : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Allocate(IFXAuthorMesh *pMesh) = 0;

	virtual IFXAuthorMeshMap* IFXAPI Clone() = 0;

	virtual IFXRESULT IFXAPI Concatenate(IFXAuthorMeshMap *in_pMapB) = 0;

	virtual U32* IFXAPI GetFaceMap() = 0;

	virtual U32* IFXAPI GetPositionMap() = 0;

	virtual U32* IFXAPI GetNormalMap() = 0;

	virtual U32* IFXAPI GetTextureMap() = 0;

	virtual U32* IFXAPI GetDiffuseMap() = 0;

	virtual U32* IFXAPI GetSpecularMap() = 0;

	virtual U32* IFXAPI GetMap(U32 mapIndex) = 0;

	virtual U32 IFXAPI GetMapSize(U32 mapIndex) = 0;

	virtual void IFXAPI SetMapSize(U32 mapIndex, U32 value) = 0;

	virtual IFXRESULT IFXAPI AllocateMaps() = 0;
};

#endif
