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

#ifndef IFXCLODManagerInterface_H
#define IFXCLODManagerInterface_H

#include "IFXUnknown.h"
#include "IFXUpdatesGroup.h"

class IFXMesh;
class IFXMeshGroup;

class IFXCLODManager;

class IFXResManager
{
public:
	virtual ~IFXResManager() {}

	virtual IFXRESULT Initialize(IFXCLODManager* pInCLODMgr, U32 meshIndex) = 0;

	virtual IFXRESULT Initialize_ResolutionZero(
								IFXCLODManager* pInCLODMgr, U32 meshIndex) = 0;

	virtual IFXRESULT UpdateMesh(IFXMesh* pIn, IFXMesh** pOut) = 0;

	virtual U32 SetResolution(U32 r) = 0;

	virtual U32 GetResolution() = 0;

	virtual U32 GetMaxResolution() = 0;

	virtual IFXUpdates*   GetUpdates() = 0;

	virtual void IncreaseResolution(U32 delta) = 0;

	virtual void DecreaseResolution(U32 delta) = 0;
};

IFXDEFINE_GUID(IID_IFXCLODManager,
0x1aba4d0d, 0x8cb6, 0x4b26, 0xa3, 0xc7, 0x36, 0x3b, 0xfd, 0xf2, 0x2, 0xf3);

class IFXCLODManager : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Initialize (
									IFXMeshGroup* pInMeshGroup,
									IFXUpdatesGroup* pInUpdatesGroup) = 0;

	virtual IFXRESULT IFXAPI Initialize(
									IFXCLODManager* pCLODManager,
									IFXMeshGroup* pInMeshGroup) = 0;

	virtual IFXRESULT IFXAPI Initialize_ResolutionZero(
							IFXMeshGroup* pInMeshGroup,
							IFXUpdatesGroup* pInUpdatesGroup) = 0;

	virtual IFXRESULT IFXAPI UpdateMesh(IFXMeshGroup* pIn, IFXMeshGroup** ppOut) = 0;

	virtual U32     IFXAPI PrevResolution() = 0;

	virtual U32     IFXAPI SetResolution(U32 r) = 0;

	virtual U32     IFXAPI GetResolution() = 0;

	virtual U32     IFXAPI GetMaxResolution() = 0;

	virtual IFXResManager* IFXAPI GetResManager(U32 i) = 0;

	virtual IFXMeshGroup* IFXAPI GetMeshGroup(void)=0;

	virtual IFXUpdatesGroup* IFXAPI GetUpdatesGroup(void) = 0;
};
#endif
