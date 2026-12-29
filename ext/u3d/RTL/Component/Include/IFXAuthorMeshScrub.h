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

#ifndef IFXAuthorMeshScrub_H
#define IFXAuthorMeshScrub_H

#include <float.h>
#include "IFXAuthorMesh.h"
#include "IFXAuthorMeshMap.h"
#include "IFXProgressCallback.h"

IFXDEFINE_GUID(IID_IFXAuthorMeshScrub,
0xC6BD0E94, 0x6EC6, 0x4FDF, 0xA7, 0x14, 0x8F, 0x89, 0x6E, 0x95, 0x3E, 0x60);

struct IFXAuthorMeshScrubParams
{
	IFXAuthorMeshScrubParams();

	BOOL bOperatateInPlace;

	BOOL bInvalidIndices;

	BOOL bZeroAreaFaces;

	F32 ZeroAreaFaceTolerance;

	BOOL bNormalizeNormals;

	BOOL bUnusedAttributes;

	BOOL RemoveUnusedMaterials;

	BOOL RemoveUnusedPositions;

	BOOL RemoveUnusedNormals;

	BOOL RemoveUnusedDiffuseColors;

	BOOL RemoveUnusedSpecularColors;

	BOOL RemoveUnusedTextureCoordinates;

};

class IFXAuthorMeshScrub : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Scrub(
								IFXAuthorMesh* pInAuthorMesh,
								IFXAuthorMesh** ppOutAuthorMesh,
								IFXAuthorMeshMap** ppOutMeshMap,
								IFXAuthorMeshScrubParams* pInParams= NULL,
								IFXProgressCallback* pInProgressCallback = NULL) = 0;
};

IFXINLINE IFXAuthorMeshScrubParams::IFXAuthorMeshScrubParams()
{
	bOperatateInPlace = FALSE;
	bInvalidIndices = TRUE;
	bZeroAreaFaces = TRUE;
	ZeroAreaFaceTolerance = 100.0f * FLT_EPSILON;
	bNormalizeNormals = FALSE;
	bUnusedAttributes = TRUE;
	RemoveUnusedMaterials = TRUE;
	RemoveUnusedPositions = FALSE;
	RemoveUnusedNormals = FALSE;
	RemoveUnusedDiffuseColors = FALSE;
	RemoveUnusedSpecularColors = FALSE;
	RemoveUnusedTextureCoordinates = FALSE;
}

#endif
