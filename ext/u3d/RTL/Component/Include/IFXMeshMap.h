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

#ifndef IFXMeshMap_H
#define IFXMeshMap_H

#include "IFXDataTypes.h"
#include "IFXResult.h"
#include "IFXAuthorMesh.h"
#include "IFXAuthorLineSet.h"
#include "IFXAuthorPointSet.h"

class IFXAuthorMeshMap;
class IFXVertexMap;

IFXDEFINE_GUID(IID_IFXMeshMap,
0xdf99c4a8, 0xfee3, 0x4351, 0x86, 0xbf, 0x22, 0xc7, 0xaa, 0x93, 0xed, 0xbb);

class IFXMeshMap : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Allocate(IFXAuthorMesh* pMesh) = 0;

	virtual IFXRESULT IFXAPI Allocate(IFXAuthorLineSet* pLineSet) = 0;

	virtual IFXRESULT IFXAPI Allocate(IFXAuthorPointSet* pPointSet) = 0;

	virtual IFXRESULT IFXAPI Allocate(IFXMeshMap* pMeshMap) = 0;

	virtual IFXRESULT IFXAPI Concatenate(IFXAuthorMeshMap* pAuthorMeshMapB) = 0;

	virtual IFXRESULT IFXAPI ConcatenateMeshMap(
									IFXMeshMap* pMeshMap,
									IFXMeshMap** ppOutMap) = 0;

	virtual	IFXRESULT IFXAPI PopulateMeshMap(IFXAuthorMeshMap* pAuthorMeshMap) = 0;

	virtual IFXRESULT IFXAPI AddIdentityMappingToMap(U32 mapIndex) = 0;

	virtual IFXRESULT IFXAPI AddMappingToMap(
								const U32 mapIndex, const U32 origVertexIndex,
								const U32 indexMesh, U32 indexVertex) = 0;

	virtual IFXVertexMap* IFXAPI GetFaceMap() = 0;
	virtual IFXVertexMap* IFXAPI GetPositionMap() = 0;
	virtual IFXVertexMap* IFXAPI GetNormalMap() = 0;
	virtual IFXVertexMap* IFXAPI GetTextureMap() = 0;
	virtual IFXVertexMap* IFXAPI GetDiffuseMap() = 0;
	virtual IFXVertexMap* IFXAPI GetSpecularMap() = 0;

	virtual IFXVertexMap* IFXAPI GetMap(U32 i) = 0;
};

#endif
