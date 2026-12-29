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

#ifndef IFXAUTHORCLODRESOURCE_H
#define IFXAUTHORCLODRESOURCE_H

#include "IFXMarkerX.h"
#include "IFXAuthorCLODMesh.h"
#include "IFXAuthorMeshMap.h"
#include "IFXMeshMap.h"
#include "IFXModifier.h"
#include "IFXDataBlockQueueX.h"
#include "IFXGenerator.h"
#include "IFXSkeleton.h"

class IFXUpdatesGroup;
class IFXCLODManager;
class IFXNeighborResControllerInterface;
class IFXUpdatesGroup;
class IFXNeighborMesh;

#define IFX_LEN_EPSILON 0.0000001f

IFXDEFINE_GUID(IID_IFXAuthorCLODResource,
0xE284A4A4, 0x9A2F, 0x4110, 0xBF, 0xCF, 0xBE, 0x32, 0xDD, 0x80, 0x23, 0xD7);

class IFXAuthorCLODResource : virtual public IFXMarkerX,
							  virtual public IFXModifier,
							  virtual public IFXGenerator
{
public:

	virtual IFXRESULT IFXAPI  GetAuthorMesh(IFXAuthorCLODMesh*& rpAuthorCLODMesh) = 0;

	virtual IFXRESULT IFXAPI  SetAuthorMesh(IFXAuthorCLODMesh* pAuthorCLODMesh) = 0;

	virtual IFXRESULT IFXAPI  SetAuthorMeshFinal(
									IFXAuthorCLODMesh* pAuthorCLODMesh) = 0;

	virtual IFXRESULT IFXAPI  GetCreaseAngle(F32& rCreaseAngle) = 0;

	virtual IFXRESULT IFXAPI  SetCreaseAngle(F32 creaseAngle) = 0;

	virtual void IFXAPI  GetNormalCreaseParameter(F32& rNormalCreaseParameter) = 0;

	virtual void IFXAPI  SetNormalCreaseParameter(F32 normalCreaseParameter) = 0;

	virtual void IFXAPI  GetNormalUpdateParameter(F32& rNormalUpdateParameter) = 0;

	virtual void IFXAPI  SetNormalUpdateParameter(F32 normalUpdateParameter) = 0;

	virtual void IFXAPI  GetNormalTolerance(F32& rNormalTolerance) = 0;

	virtual void IFXAPI  SetNormalTolerance(F32 normalTolerance) = 0;

	virtual F32 IFXAPI  GetCLODLevel() = 0;

	virtual IFXRESULT IFXAPI  SetCLODLevel( F32 inCLODRatio ) = 0;

	virtual IFXRESULT IFXAPI  GetAuthorMeshMap(IFXMeshMap** ppAuthorMeshMap) = 0;

	virtual IFXRESULT IFXAPI  SetAuthorMeshMap(IFXMeshMap* pAuthorMeshMap) = 0;

	virtual IFXRESULT IFXAPI  GetRenderMeshMap(IFXMeshMap** ppRenderMeshMap) = 0;

	virtual IFXRESULT IFXAPI  SetRenderMeshMap(IFXMeshMap* pRenderMeshMap) = 0;

	virtual IFXSkeleton* IFXAPI GetBones( void ) = 0;
	virtual IFXRESULT IFXAPI SetBones( IFXSkeleton* pBonesGen ) = 0;

	virtual IFXRESULT IFXAPI  Transfer() = 0;

	virtual void IFXAPI  GetExcludeNormals(BOOL& bExcludeNormals) = 0;
	virtual void IFXAPI  SetExcludeNormals(BOOL  bExcludeNormals) = 0;

	virtual IFXCLODManager* IFXAPI GetCLODController() = 0;

	virtual IFXNeighborResControllerInterface* IFXAPI GetNeighborResController() = 0;

	virtual IFXRESULT IFXAPI  GetCLODAuto(BOOL* pbOutCLODAuto) = 0;

	virtual IFXRESULT IFXAPI  SetCLODAuto(BOOL bInCLODAuto) = 0;

	virtual IFXRESULT IFXAPI  GetCLODBias(F32* pOutCLODBias) = 0;

	virtual IFXRESULT IFXAPI  SetCLODBias(F32 inCLODBias) = 0;

	virtual IFXRESULT IFXAPI  BuildDataBlockQueue() = 0;
	virtual void IFXAPI  GetDataBlockQueueX(IFXDataBlockQueueX*& rpDataBlockQueueX) = 0;

	virtual const IFXVector4& IFXAPI GetBoundingSphere() = 0;

	virtual IFXRESULT IFXAPI  SetBoundingSphere(const IFXVector4& vInBoundingSphere)=0;

	virtual const IFXMatrix4x4& IFXAPI GetTransform()=0;

	virtual IFXRESULT IFXAPI  SetTransform(const IFXMatrix4x4& tInTransform)=0;

	virtual IFXRESULT IFXAPI  GetMeshGroup(IFXMeshGroup**) = 0;

	virtual IFXRESULT IFXAPI  GetUpdatesGroup(IFXUpdatesGroup**) = 0;

	virtual IFXRESULT IFXAPI  GetNeighborMesh(IFXNeighborMesh**) = 0;
};

#endif
