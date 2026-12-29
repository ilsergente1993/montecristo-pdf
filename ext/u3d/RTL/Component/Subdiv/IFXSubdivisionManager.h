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

#ifndef IFXSUBDIVISIONMANAGER_DOT_H
#define IFXSUBDIVISIONMANAGER_DOT_H

#include "IFXSubdivManagerInterface.h"
#include "IFXTQTTriangleAllocator.h"
#include "IFXVertexAllocator.h"
#include "IFXTQTBaseTriangle.h"
#include "IFXAdaptiveMetric.h"
#include "IFXButterflyScheme.h"

class IFXSubdivisionManager : public IFXSubdivisionManagerInterface
{

public:

    IFXSubdivisionManager();
    virtual ~IFXSubdivisionManager();

    IFXRESULT  IFXAPI 	 SetBool       (BooleanProperty,   BOOL bValue);
    IFXRESULT  IFXAPI 	 GetBool       (BooleanProperty,   BOOL *pbValue);
    IFXRESULT  IFXAPI 	 SetInteger    (IntegerProperty,   U32 uValue);
    IFXRESULT  IFXAPI 	 GetInteger    (IntegerProperty,   U32 *puValue);
    IFXRESULT  IFXAPI 	 SetFloat      (FloatProperty,   F32 fValue);
    IFXRESULT  IFXAPI 	 GetFloat      (FloatProperty,   F32 *pfValue);

    IFXRESULT  IFXAPI 	 ConsolidateLevel (U32 uLevel);
    IFXRESULT  IFXAPI 	 ResetAll();
    IFXRESULT  IFXAPI 	 SetAdaptiveMetric (IFXAdaptiveMetric *pInterface);
    IFXRESULT  IFXAPI 	 GetAdaptiveMetric (IFXAdaptiveMetric **ppMetric);
    IFXRESULT  IFXAPI 	 InitMesh      (IFXMeshGroup   *pMeshGrp,
                               IFXNeighborMesh* pNeighborMesh );

  void      CopyVertexData  (IFXMeshGroup *pMeshGroup);

  IFXRESULT  IFXAPI 	 UpdateMesh    (IFXMeshGroup **pOutMeshGrp, BOOL *pUpdated);

    static const U32  m_uMaxBaseMeshSize;

private:

    friend class IFXTQTTriangle;

    U32     m_puInteger  [MAX_NUM_INTEGER_PROPERTIES];
    F32     m_pfFloat    [MAX_NUM_FLOAT_PROPERTIES];
    BOOL    m_pbBoolean  [MAX_NUM_BOOLEAN_PROPERTIES];

    static const F32  m_fMaxSurfaceTensionParam;
    static const F32  m_fMinSurfaceTensionParam;

    IFXAdaptiveMetric *m_pAdaptiveMetric;

    IFXMeshGroup    *m_pOutputMeshGrp;

    IFXTQTBaseTriangle  *m_pBaseTriangle;
  IFXTQTVertex      **m_ppBaseVertex;
    U32           m_uNumBaseTriangles;
  U32           m_uNumBaseVertices;

    IFXTQTTriangleAllocator     *m_pTriangleAllocator;
    IFXVertexAllocator          *m_pVertexAllocator;

  F32 m_uOutMshInitial_ratio;
  U32 m_numOutVertsIncr;
  U32 m_numOutFacesIncr;
  U32 m_uNumOutMeshes;
  U32*m_pOutMshVtxCnt;

    IFXButterflyScheme          *m_pButterflyScheme;

    BOOL                        m_bDontUpdate;
  BOOL            m_bUpdateRequired;
  BOOL            m_bReallocateOutputMesh;

    void SetDefaultProperties();
    BOOL CheckRangeAndScaling (FloatProperty property,  F32 *pfValue);
    void Update();
  IFXRESULT AllocateFreeLists();
  IFXRESULT DeallocateFreeLists();
    IFXRESULT AllocateOutputMesh(IFXMeshGroup *pInputMeshGrp);
  IFXRESULT ReallocateOutputMesh ();
    IFXRESULT DeallocateOutputMesh();
    IFXRESULT AddRenderTriangle(IFXTQTTriangle *pTriangle);
    IFXRESULT AddRenderCrackFillTriangle(IFXTQTTriangle *pTriangle,
    IFXTQTVertex *pCorner[3],
    IFXTQTTriangle::SametOrientation bSametOrientation);
    IFXButterflyScheme *GetSubdivisionScheme();
  void AllocateBaseMesh (IFXMeshGroup *pMeshGrp, U32 *pFaceOffsetTable);
  void ResetOutputMeshGroup (IFXMeshGroup   *pMeshGrp);
};

IFXINLINE IFXRESULT IFXSubdivisionManager::GetAdaptiveMetric (IFXAdaptiveMetric **ppMetric)
{
    *ppMetric = this->m_pAdaptiveMetric;

    return IFX_OK;
}

#endif
