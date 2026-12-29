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

#ifndef IFXSUBDIVISIONMANAGERINTERFACE_DOT_H
#define IFXSUBDIVISIONMANAGERINTERFACE_DOT_H

#include "IFXMeshGroup.h"
#include "IFXNeighborMesh.h"

class IFXAdaptiveMetric;

#define IFX_E_SUBDIVMGR_NON_MANIFOLD_TOPOLOGY	    MAKE_IFXRESULT_FAIL( IFXRESULT_SUBDIV, 0x0000 )
#define IFX_E_SUBDIVMGR_LARGE_MESHES_UNSUPPORTED	MAKE_IFXRESULT_FAIL( IFXRESULT_SUBDIV, 0x0001 )
#define IFX_E_SUBDIVMGR_NEIGHBOR_MESH_CREATION	    MAKE_IFXRESULT_FAIL( IFXRESULT_SUBDIV, 0x0002 )

class IFXSubdivisionManagerInterface
{

public:
    virtual ~IFXSubdivisionManagerInterface() {}

    enum BooleanProperty    {Adaptive, CrackFilling, NormalSubdivision,
							 TexCoordSubdivision, LazyEvaluation,
	                         MAX_NUM_BOOLEAN_PROPERTIES};

	enum IntegerProperty    {MaxComputeDepth, MaxRenderDepth, CurrentComputeDepth,
                             MaxTriangleAllocation, MaxVertexAllocation,
                             InitialTriangleAllocation, InitialVertexAllocation,
                             GrowTriangleAllocation, GrowVertexAllocation,
                             LazyEvaluationLimit, MAX_NUM_INTEGER_PROPERTIES};

	enum FloatProperty      {SurfaceTension,
	                         MAX_NUM_FLOAT_PROPERTIES};

    virtual IFXRESULT IFXAPI  SetBool 	    (BooleanProperty property, 	BOOL bValue) = 0;

	virtual IFXRESULT IFXAPI  GetBool 	    (BooleanProperty property, 	BOOL *pbValue) = 0;

  	virtual IFXRESULT IFXAPI  SetInteger    (IntegerProperty property, 	U32 uValue) = 0;

    virtual IFXRESULT IFXAPI  GetInteger    (IntegerProperty property, 	U32 *puValue) = 0;

     virtual IFXRESULT IFXAPI  SetFloat      (FloatProperty property, 	F32 fValue) = 0;

    virtual IFXRESULT IFXAPI  GetFloat      (FloatProperty property, 	F32 *pfValue) = 0;

	virtual IFXRESULT IFXAPI  SetAdaptiveMetric (IFXAdaptiveMetric *pInterface) = 0;

    virtual IFXRESULT IFXAPI  GetAdaptiveMetric (IFXAdaptiveMetric **ppMetric) = 0;

	virtual IFXRESULT IFXAPI  InitMesh 			(IFXMeshGroup 	*pMeshGrp,
	                                     IFXNeighborMesh* pNeighborMesh ) = 0;

	virtual IFXRESULT IFXAPI  UpdateMesh(IFXMeshGroup **pOutMeshGrp, BOOL *pUpdated) = 0;

    virtual IFXRESULT IFXAPI  ConsolidateLevel (U32 uLevel) = 0;

    virtual IFXRESULT IFXAPI  ResetAll() = 0;
};

#endif
