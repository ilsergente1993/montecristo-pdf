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

#ifndef IFXAuthorGeomCompiler_H__
#define IFXAuthorGeomCompiler_H__

#include "IFXSceneGraph.h"
#include "IFXAuthorMesh.h"
#include "IFXAuthorCLODGen.h"
#include "IFXAuthorCLODResource.h"
#include "IFXAuthorMeshScrub.h"
#include "IFXAuthorMeshMap.h"
#include "IFXMarkerX.h"
#include "IFXProgressCallback.h"

IFXDEFINE_GUID(IID_IFXAuthorGeomCompiler,
0x5321D219, 0xA085, 0x4581, 0xBB, 0x94, 0x0A, 0xFB, 0xA7, 0x55, 0x31, 0x7E);

struct IFXAuthorCLODCompressionParams
{
	IFXAuthorCLODCompressionParams();

	BOOL bSetDefaultQuality;

	U32 uDefaultQuality;

	BOOL bSetPositionQuality;

	U32 uPositionQuality;

	BOOL bSetTexCoordQuality;

	U32 uTexCoordQuality;

	BOOL bSetNormalQuality;

	U32 uNormalQuality;

	BOOL bSetDiffuseQuality;

	U32 uDiffuseQuality;

	BOOL bSetSpecularQuality;

	U32 uSpecularQuality;

	BOOL bSetMinimumResolution;

	U32 uMinimumResolution;

	BOOL bSetNormalCreaseParameter;

	F32 fNormalCreaseParameter;

	BOOL bSetNormalUpdateParameter;

	F32 fNormalUpdateParameter;

	BOOL bSetNormalTolerance;

	F32 fNormalTolerance;

	BOOL bSetStreamingPriority;

	U32 uStreamingPriority;

	BOOL bSetExcludeNormals;
	BOOL bExcludeNormals;
};

IFXINLINE IFXAuthorCLODCompressionParams::IFXAuthorCLODCompressionParams()
{
	bSetDefaultQuality = FALSE;
	uDefaultQuality = IFX_DEFAULT_QUALITY_FACTOR;

	bSetPositionQuality = FALSE;
	uPositionQuality = IFX_DEFAULT_QUALITY_FACTOR;

	bSetTexCoordQuality = FALSE;
	uTexCoordQuality = IFX_DEFAULT_QUALITY_FACTOR;

	bSetNormalQuality = FALSE;
	uNormalQuality = IFX_DEFAULT_QUALITY_FACTOR;

	bSetDiffuseQuality = FALSE;
	uDiffuseQuality = IFX_DEFAULT_QUALITY_FACTOR;

	bSetSpecularQuality = FALSE;
	uSpecularQuality = IFX_DEFAULT_QUALITY_FACTOR;

	bSetMinimumResolution = FALSE;
	uMinimumResolution = 0;

	bSetNormalCreaseParameter = FALSE;
	fNormalCreaseParameter = 0.9f;

	bSetNormalUpdateParameter = FALSE;
	fNormalUpdateParameter = 0.5f;

	bSetNormalTolerance = FALSE;
	fNormalTolerance = 0.985f;

	bSetStreamingPriority = FALSE;
	uStreamingPriority = 256;

	bSetExcludeNormals = FALSE;
	bExcludeNormals = FALSE;
}

struct IFXAuthorGeomCompilerParams
{
	IFXAuthorGeomCompilerParams();

	BOOL bScrub;

	IFXAuthorMeshScrubParams ScrubParams;

	BOOL bCLOD;

	IFXAuthorCLODGenParam CLODParams;

	BOOL bCompressSettings;

	IFXAuthorCLODCompressionParams CompressParams;

	IFXProgressCallback* pProgressCallback;
};

class IFXAuthorGeomCompiler : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  SetSceneGraph(IFXSceneGraph*) = 0;

	virtual IFXRESULT IFXAPI  Compile(IFXString& rName,IFXAuthorMesh* in_pMesh,
					IFXAuthorCLODResource** out_ppResource,
					BOOL forceCompress,
					IFXAuthorGeomCompilerParams* in_pParams= NULL) = 0;

	virtual IFXRESULT IFXAPI  Recompile(IFXAuthorCLODResource* in_pResource,
					IFXAuthorMeshMap* in_pMeshMap,
					IFXAuthorMeshMap** out_ppMeshMap = NULL
					  ) = 0;
};

inline IFXAuthorGeomCompilerParams::IFXAuthorGeomCompilerParams()
{
	bScrub = TRUE;
	bCLOD = TRUE;
	bCompressSettings = TRUE;
	pProgressCallback = NULL;
}

#endif
