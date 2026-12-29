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

#ifndef IFXAuthorCLODGen_H__
#define IFXAuthorCLODGen_H__

#include "IFXAuthorCLODMesh.h"
#include "IFXProgressCallback.h"
#include "IFXAuthorMeshMap.h"

IFXDEFINE_GUID(IID_IFXAuthorCLODGen,
0x106BCE29, 0xBD0A, 0x4B9E, 0x8E, 0xA3, 0x6F, 0xEE, 0xAC, 0xA2, 0x9E, 0xB6);

enum IFXAuthorCLODNormalsMode
{
	NoNormals=0,
	NoUpdates,
	UpdateToParent,
	TrackSurfaceChanges,

	NM_PAD_4BYTES=0xFFFFFFFF

};

class IFXAuthorCLODGenParam
{
public:
	IFXAuthorCLODGenParam();

	BOOL	MergeWithin;
	F32		MergeThresh;

	IFXAuthorCLODNormalsMode		NormalsMode;
	F32							NormalsCreaseAngle;

};

class IFXAuthorCLODGen : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Generate(	const IFXAuthorCLODGenParam* in_pParams,
								IFXProgressCallback* in_pProgress,
								IFXAuthorCLODMesh* in_pMesh,
								IFXAuthorCLODMesh** out_ppMesh,
								IFXAuthorMeshMap** out_ppMapping) = 0;

};

inline 	IFXAuthorCLODGenParam::IFXAuthorCLODGenParam()
{
	NormalsCreaseAngle = 75.0f;
	NormalsMode = TrackSurfaceChanges;
	MergeThresh = -1.0f;
	MergeWithin = FALSE;
}

#endif
