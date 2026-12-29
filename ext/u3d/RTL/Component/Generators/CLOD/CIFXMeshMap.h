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

#ifndef CIFXMeshMap_H
#define CIFXMeshMap_H

#include "IFXAuthorMesh.h"
#include "IFXMeshMap.h"

class CIFXMeshMap : public IFXMeshMap
{
public:

	U32 IFXAPI 			AddRef ();
	U32 IFXAPI 			Release ();
	IFXRESULT IFXAPI 	QueryInterface ( IFXREFIID interfaceId, void** ppInterface );

	IFXRESULT IFXAPI 	Allocate(IFXAuthorMesh* pMesh);
	IFXRESULT IFXAPI 	Allocate(IFXAuthorLineSet* pLineSet);
	IFXRESULT IFXAPI 	Allocate(IFXAuthorPointSet* pPointSet);

	IFXRESULT IFXAPI 	Allocate(IFXMeshMap* pMeshMap);

	IFXRESULT IFXAPI 	Concatenate(IFXAuthorMeshMap* pMapB);
	IFXRESULT IFXAPI 	ConcatenateMeshMap(IFXMeshMap* pMeshMap,IFXMeshMap** ppOutMap);
	IFXRESULT IFXAPI 	PopulateMeshMap(IFXAuthorMeshMap* pAuthorMeshMap);
	IFXRESULT IFXAPI 	AddIdentityMappingToMap(U32 mapIndex);

	IFXRESULT IFXAPI	AddMappingToMap(
							const U32 mapIndex, const U32 origVertexIndex,
							const U32 indexMesh, U32 indexVertex);

	IFXVertexMap* IFXAPI GetFaceMap();
	IFXVertexMap* IFXAPI GetPositionMap();
	IFXVertexMap* IFXAPI GetNormalMap();
	IFXVertexMap* IFXAPI GetTextureMap();
	IFXVertexMap* IFXAPI GetDiffuseMap();
	IFXVertexMap* IFXAPI GetSpecularMap();
	IFXVertexMap* IFXAPI GetMap(U32 i);

    friend IFXRESULT IFXAPI_CALLTYPE CIFXMeshMap_Factory(
										IFXREFIID interfaceId, void** ppInterface );

private:
	CIFXMeshMap();
	virtual ~CIFXMeshMap();

	IFXRESULT Construct( U32* pMapSizes );

	IFXVertexMap* m_pMaps[6];
	U32 m_refCount;
};

#endif
