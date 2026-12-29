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

#ifndef IFXMESHGROUP_H
#define IFXMESHGROUP_H

#include "IFXUnknown.h"
#include "IFXRenderable.h"
#include "IFXEnums.h"

class IFXBoundHierarchy;
class IFXMesh;
class IFXInterleavedData;

IFXDEFINE_GUID(IID_IFXMeshGroup,
0x3d825567, 0x276b, 0x4eaa, 0x9c, 0x8d, 0x4f, 0xd, 0x94, 0x8c, 0xab, 0xcf);

class IFXMeshGroup : virtual public IFXRenderable
{
public:

	virtual IFXRESULT IFXAPI Allocate(U32 numMeshes) = 0;

	using IFXRenderable::TransferData;
	virtual IFXRESULT IFXAPI TransferData(
									IFXMeshGroup& rMeshGroup,
									IFXMeshAttributes transferAttr,
									IFXMeshAttributes copyAttr,
									BOOL isCopyShaders) = 0;

	virtual U32 IFXAPI GetNumMeshes() = 0;

	virtual IFXRESULT IFXAPI GetMesh(U32 meshNum, IFXMesh*& pMesh) = 0;

	virtual IFXRESULT IFXAPI SetMesh(U32 meshNum, IFXMesh* pMesh) = 0;

	virtual const IFXVector4& IFXAPI CalcBoundingSphere() = 0;

	virtual IFXRESULT IFXAPI ReverseNormals() = 0;

	virtual IFXRESULT IFXAPI GetBoundHierarchy(
									IFXBoundHierarchy** ppOutBoundHierarchy) = 0;
};
typedef IFXSmartPtr<IFXMeshGroup> IFXMeshGroupPtr;

#endif
