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

#ifndef IFXNeighborResControllerInterface_h
#define IFXNeighborResControllerInterface_h

class IFXUpdatesGroup;
class IFXResolutionChange;

class IFXCLODManager;
class IFXNeighborMesh;
class IFXVertexMapGroup;

class IFXDistalEdgeMerge
{
public:

	U32 m_otherVertex;

	U32 m_meshA;
	U32 m_faceA;

	U32 m_cornerA;

	U32 m_meshB;
	U32 m_faceB;

	U32 m_cornerB;

	IFXDistalEdgeMerge* m_pNext;
};

class IFXNeighborResControllerInterface
{
public:

	virtual IFXRESULT IFXAPI  InitMesh(
								IFXMeshGroup* pMeshGroup,
								IFXCLODManager* pCLODManager,
								IFXNeighborMesh* pNeighborMesh,
								IFXUpdatesGroup* pUpdatesGroup,
								IFXVertexMapGroup* pVertexMapGroup) = 0;

	virtual IFXRESULT IFXAPI  Initialize(
									IFXNeighborMesh* pNeighborMesh,
									IFXUpdatesGroup* pUpdatesGroup) = 0;

	virtual IFXDistalEdgeMerge* IFXAPI GetDistalEdgeMerges(U32 resolution) = 0;

	virtual void IFXAPI  SetDistalEdgeMerges(U32 resolution, IFXDistalEdgeMerge* pList) = 0;

	virtual IFXDistalEdgeMerge* IFXAPI AllocateDistalEdgeRecord() = 0;

	virtual void IFXAPI  SetResolution(U32 resolution) = 0;

	virtual void IFXAPI  IncreaseResolution() = 0;

	virtual void IFXAPI  DecreaseResolution() = 0;

protected:
	virtual ~IFXNeighborResControllerInterface() {};
};

extern "C"
{

IFXNeighborResControllerInterface* IFXCreateNeighborResController();
void IFXDeleteNeighborResController(IFXNeighborResControllerInterface* pController);
}

#endif
