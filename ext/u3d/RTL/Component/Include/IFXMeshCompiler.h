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

#ifndef IFXMeshCompiler_H
#define IFXMeshCompiler_H

#include "IFXAuthorCLODMesh.h"
#include "IFXAuthorMeshMap.h"
#include "IFXUpdatesGroup.h"
#include "IFXMesh.h"

class IFXMeshMap;

IFXDEFINE_GUID(IID_IFXMeshCompiler,
0x5d733ac1, 0xf9a, 0x11d4, 0xbe, 0x4c, 0x0, 0xa0, 0xc9, 0xd6, 0xab, 0x25);

struct IFXMeshSize
{
  IFXMeshSize();
  IFXVertexAttributes VertexAttributes;
  U32 NumVertices;
  U32 NumFaces;
  U32 NumResolutionChanges;
  U32 NumFaceUpdates;
};

class IFXMeshCompiler : public IFXUnknown
{
public:

    virtual IFXRESULT IFXAPI PreviewCompile(IFXAuthorCLODMesh* pInputMesh) = 0;

    virtual IFXRESULT IFXAPI InitCompile(
								IFXAuthorCLODMesh*,
								U32 numOutputSizes,
								IFXMeshSize* OutputSizeArray) = 0;

    virtual IFXRESULT IFXAPI Compile() = 0;

    virtual IFXMeshGroup* IFXAPI GetMeshGroup() = 0;

    virtual IFXUpdatesGroup* IFXAPI GetUpdatesGroup() = 0;

    virtual IFXMeshMap* IFXAPI GetMeshMap() = 0;

    virtual IFXRESULT IFXAPI GetIFXMeshSizes(
									U32* pNumSizes,
									IFXMeshSize** ppMeshSizes)  = 0;

    virtual void IFXAPI SetCosMaxNormalError(F32 fCosMaxNormalError) = 0;

    virtual F32 IFXAPI GetCosMaxNormalError() = 0;
};

IFXINLINE IFXMeshSize::IFXMeshSize()
{

	NumVertices = 0;
	NumFaces = 0;
	NumFaceUpdates = 0;
	NumResolutionChanges = 0;
}

#endif
