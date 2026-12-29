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
#ifndef CLODGENERATOR_DOT_H
#define CLODGENERATOR_DOT_H
#include "IFXAuthorCLODAccess.h"

#include "IFXAuthorCLODMesh.h"
#include "IFXAuthorMeshMap.h"
#include "IFXProgressCallback.h"

class VertexPairContractor;

class CLODGenerator
{
public:
	typedef void (* PROGRESS_CALLBACK) (U32 pairsRemaining, void* pUserData);

	IFXRESULT	SetInputMesh(IFXAuthorMesh* pMesh);
	IFXRESULT	Generate();
	IFXAuthorCLODMesh*	GetOutputMesh();
	IFXAuthorMeshMap * GetMeshMap();

    void   SetProgressCallBack(IFXProgressCallback *pPCB) { m_pProgress = pPCB; };

	IFXRESULT	Kill ();

	IFXRESULT	EnableUnconnectedVertexMerge(F32 maxDistance,
						BOOL acrossObjectsOnly = TRUE);
	IFXRESULT   DisableUnconnectedVertexMerge();

	IFXRESULT	SetNormalModeTrackSurfaceChanges(F32 creaseAngle);

	IFXRESULT	SetNormalModeNoUpdates();

	IFXRESULT	SetNormalModeNone();

	IFXRESULT	SetMaxNormalChange(F32 maxNormalChange);

	CLODGenerator( U32 baseVert, U32* pBaseVert );
	~CLODGenerator();

	typedef enum
	{
		None=0,
		NoUpdates,
		UpdateToParent,
		TrackSurfaceChanges,
		NM_PAD_4BYTES=0xFFFFFFFF
	} NormalsMode;

	class Params
	{
	public:
		IFXAuthorCLODMesh		*pMesh;
		F32		mergeThresh;
		BOOL	mergeWithin;
		PROGRESS_CALLBACK progressCallback;
		U32		progressFrequency;
		void	*pProgressCallBackUserData;
		U32		numBaseVertices;
		U32		*baseVertices;
		NormalsMode		normalsMode;
		F32		normalsCreaseAngle;
		F32		*meshDamage;
		IFXAuthorMeshMap		*pMeshMap;
		F32		maxNormalChange;
	};

private:

	CLODGenerator() { };

	VertexPairContractor	*m_pVPC;
	Params					m_Params;
	BOOL					m_GenerateRunning;
	BOOL					m_GenerateCompletedOK;
    IFXProgressCallback     *m_pProgress;

};

#endif
