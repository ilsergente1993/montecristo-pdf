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

#ifndef IFXAuthorCLODMesh_H
#define IFXAuthorCLODMesh_H

#include "IFXAuthorMesh.h"
#include "IFXAuthorUpdate.h"

IFXDEFINE_GUID(IID_IFXAuthorCLODMesh,
0xAC25DA88, 0xE651, 0x4C6A, 0xB6, 0x90, 0xB5, 0xD7, 0xC1, 0xE4, 0x00, 0xEE);

class IFXAuthorCLODMesh : public IFXAuthorMesh
{
public:

	virtual IFXRESULT IFXAPI  SetUpdates(IFXAuthorVertexUpdate* pUpdates) = 0;

	virtual IFXRESULT IFXAPI  GetUpdates(IFXAuthorVertexUpdate** ppOutUpdates) = 0;

	virtual IFXRESULT IFXAPI  GetVertexUpdate(
									U32 index,
									const IFXAuthorVertexUpdate*& pOutVertexUpdate) = 0;

	virtual IFXRESULT IFXAPI  SetVertexUpdate(
									U32 index,
									const IFXAuthorVertexUpdate* pInVertexUpdate) = 0;

	virtual U32 IFXAPI 	SetMaxResolution(U32 maxResolution) = 0;

	virtual U32 IFXAPI  GetMaxResolution() = 0;

	virtual U32 IFXAPI  SetMinResolution(U32 in_minResolution) = 0;

	virtual U32 IFXAPI  GetMinResolution() = 0;

	virtual U32 IFXAPI  SetFinalMaxResolution(U32 in_finalMaxResolution) = 0;

	virtual U32 IFXAPI  GetFinalMaxResolution() = 0;

	virtual U32 IFXAPI  SetResolution(U32 in_newResolution) = 0;

	virtual U32 IFXAPI  GetResolution() = 0;
};

#endif
