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
#ifndef __CIFXAuthorMeshMap_H__
#define __CIFXAuthorMeshMap_H__

#include "IFXAuthorMeshMap.h"
#include "IFXDataTypes.h"
#include "IFXResult.h"
#include "IFXAuthorMesh.h"

 class CIFXAuthorMeshMap : IFXAuthorMeshMap
{
public:
	CIFXAuthorMeshMap();
	virtual ~CIFXAuthorMeshMap();

	U32 IFXAPI 			AddRef ();
	U32 IFXAPI 			Release ();
	IFXRESULT IFXAPI 	QueryInterface ( IFXREFIID interfaceId, void** ppInterface );

	IFXRESULT IFXAPI 	Allocate(IFXAuthorMesh *pMesh);

	IFXRESULT IFXAPI 	AllocateMaps();

	IFXAuthorMeshMap* IFXAPI Clone();

	IFXRESULT IFXAPI 	Concatenate(IFXAuthorMeshMap *in_pMapB);

	U32* IFXAPI 	GetFaceMap();
	U32* IFXAPI 	GetPositionMap();
	U32* IFXAPI 	GetNormalMap();
	U32* IFXAPI 	GetTextureMap();
	U32* IFXAPI 	GetDiffuseMap();
	U32* IFXAPI 	GetSpecularMap();

	U32* IFXAPI 	GetMap(U32 mapIndex);
	U32  IFXAPI 	GetMapSize(U32 mapIndex);
	void IFXAPI 	SetMapSize(U32 mapIndex, U32 value);

private:
	U32 *m_pMaps[6];
	U32 m_MapSizes[6];
	U32 m_refCount;

	IFXRESULT internalAlloc();
};

#endif
