//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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

#ifndef __IFXBONEWEIGHTSMODIFIER_H__
#define __IFXBONEWEIGHTSMODIFIER_H__

#include "IFXUnknown.h"
#include "IFXBones.h"
#include "IFXModifier.h"

IFXDEFINE_GUID(IID_IFXBoneWeightsModifier,
0xee447627, 0x5449, 0x4ed4, 0x84, 0x84, 0x12, 0x83, 0xaa, 0x9e, 0xc7, 0x9a);

class IFXBoneWeightsModifier : virtual public IFXModifier
{
public:

virtual	IFXRESULT IFXAPI GetTotalBoneWeightCount(U32 meshIndex,
												 U32 *pTotalWeightCount) =0;

virtual	IFXRESULT IFXAPI GetBoneWeightCount(U32 vertexIndex,
											U32 meshIndex,
											U32 *pWeightCount)	=0;

virtual	IFXRESULT IFXAPI GetBoneWeights(U32 vertexIndex,U32 meshIndex,
										U32 weightCount,U32 *pBoneIDs,
										F32 *pBoneWeights) =0;

virtual	IFXRESULT IFXAPI SetTotalBoneWeightCountForAuthorMesh(
	U32 totalVertexCount)=0;

virtual IFXRESULT IFXAPI SetBoneWeightsForAuthorMesh(U32 vertexIndex,
													 U32 weightCount,
													 U32 *pBoneIDs,
													 F32 *pBoneWeights) =0;

virtual IFXRESULT IFXAPI GetAuthorMeshBoneWeights(U32 vertexIndex,
												  U32 *pWeightCount,
												  const U32 **ppBoneIDs,
												  const F32 **ppBoneWeights) =0;
};

#endif
