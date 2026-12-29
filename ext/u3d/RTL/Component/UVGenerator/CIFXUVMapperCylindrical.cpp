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

#include "CIFXUVMapperCylindrical.h"

CIFXUVMapperCylindrical::CIFXUVMapperCylindrical() : CIFXUVMapperNone(TRUE)
{
}

CIFXUVMapperCylindrical::~CIFXUVMapperCylindrical()
{
}

IFXRESULT IFXAPI_CALLTYPE CIFXUVMapperCylindrical_Factory( IFXREFIID interfaceId, void** ppInterface )
{
  IFXRESULT result;

  if ( ppInterface )
  {

    CIFXUVMapperCylindrical *pComponent = new CIFXUVMapperCylindrical;

    if ( pComponent )
    {

      pComponent->AddRef();

      result = pComponent->QueryInterface( interfaceId, ppInterface );

      pComponent->Release();
    }
    else
      result = IFX_E_OUT_OF_MEMORY;
  }
  else
    result = IFX_E_INVALID_POINTER;

  return result;
}

BOOL CIFXUVMapperCylindrical::NeedToMap(IFXMesh& rMesh, IFXUVMapParameters* pParams)
{
  BOOL bRet = FALSE;

  if(pParams)
  {
    IFXMeshAttributes eRenderTCs = rMesh.GetRenderTexCoordsInUse();

    if(!(eRenderTCs[IFX_MESH_RENDER_TC0 + pParams->uTextureLayer]))
    {
      eRenderTCs |= IFX_MESH_RENDER_TC0 + pParams->uTextureLayer;
      rMesh.SetRenderTexCoordsInUse(eRenderTCs);
    }

    IFXUVMapParameters& rUVMapperParams = rMesh.GetUVMapParameters(pParams->uTextureLayer);
    IFXInterleavedData* pData = 0;
    rMesh.GetMeshData( IFX_MESH_RENDER_TC0 + pParams->uTextureLayer, pData );

    if(!pData)
    {
      IFXCreateComponent(CID_IFXInterleavedData, IID_IFXInterleavedData, (void**)&pData);

      if(pData)
      {
        rMesh.SetMeshData(IFX_MESH_RENDER_TC0 + pParams->uTextureLayer, pData);
      }
      else
      {
        return FALSE;
      }
    }

    if(pData->GetNumVertices() < rMesh.GetMaxNumVertices())
    {
      bRet = TRUE;
    }
    else if(! (pParams->mWrapTransformMatrix == rUVMapperParams.mWrapTransformMatrix) )
    {
      bRet = TRUE;
    }
    else if(! (IFX_UV_CYLINDRICAL == rUVMapperParams.eWrapMode) )
    {
      bRet = TRUE;
    }
    else if(! (pParams->eOrientation == rUVMapperParams.eOrientation))
    {
      bRet = TRUE;
    }

    IFXRELEASE(pData);
  }

  return bRet;
}

IFXRESULT CIFXUVMapperCylindrical::Map( IFXMesh& rMesh,
                    IFXUVMapParameters* pParams,
                    IFXMatrix4x4* pModelMatrix,
                    IFXMatrix4x4* pViewMatrix,
                    const IFXLightSet* pLightSet)
{
  IFXRESULT rc = IFX_OK;

  if(IFXSUCCESS(rc))
  {
    IFXVector3Iter v3iVertex;
    IFXVector2Iter v2iTexture;

    IFXVector3* pvVertex;
    IFXVector2* pvTexCoord;
    IFXVector3  vMin, vMax;
    U32     uNumVertex;
    U32     uIndex;

    IFXVector3 vTransformedPoint;

    IFXMatrix4x4 invertedWrap;
    invertedWrap.Invert3x4(pParams->mWrapTransformMatrix);

    uNumVertex=rMesh.GetNumVertices();
    switch(pParams->eOrientation)
    {
    case IFX_UV_VERTEX:
      rMesh.GetPositionIter(v3iVertex);
      break;
    case IFX_UV_NORMAL:
      rMesh.GetNormalIter(v3iVertex);
      break;
    default:
      rc = IFX_E_UNSUPPORTED;
    }

    if(IFXSUCCESS(rc))
    {

      pvVertex = v3iVertex.Index(0);
      invertedWrap.TransformVector(*pvVertex, vTransformedPoint);
      vMin = vTransformedPoint;
      vMax = vTransformedPoint;

      U32 i;
      for( i = 0; i < uNumVertex; i++)
      {
        pvVertex = v3iVertex.Next();
        invertedWrap.TransformVector(*pvVertex, vTransformedPoint);

        if(vTransformedPoint.X() < vMin.X())
          vMin.X() = vTransformedPoint.X();
        if(vTransformedPoint.Y() < vMin.Y())
          vMin.Y() = vTransformedPoint.Y();
        if(vTransformedPoint.Z() < vMin.Z())
          vMin.Z() = vTransformedPoint.Z();

        if(vTransformedPoint.X() > vMax.X())
          vMax.X() = vTransformedPoint.X();
        if(vTransformedPoint.Y() > vMax.Y())
          vMax.Y() = vTransformedPoint.Y();
        if(vTransformedPoint.Z() > vMax.Z())
          vMax.Z() = vTransformedPoint.Z();
      }

      v3iVertex.PointAt(0);
    }

    if(IFXSUCCESS(rc))
    {
      IFXInterleavedData* pData = 0;
      rMesh.GetMeshData(IFX_MESH_RENDER_TC0 + pParams->uTextureLayer, pData);

      if(pData->GetNumVertices() < rMesh.GetMaxNumVertices())
      {
        U32 uVectorSize = sizeof(IFXVector2);
        pData->Allocate(1, &uVectorSize, rMesh.GetMaxNumVertices());
      }
      pData->GetVectorIter(0, v2iTexture);

      IFXVector3 boxSize;
      boxSize.Subtract(vMax, vMin);

      if(boxSize.X())
        boxSize.X() = 1.0f / boxSize.X();
      if(boxSize.Y())
        boxSize.Y() = 1.0f / boxSize.Y();
      if(boxSize.Z())
        boxSize.Z() = 0.98f / boxSize.Z();

      IFXVector3 offset;
      offset.Set(0.5f,0.5f,0.5f);

      F32 dX, dY;
      F64 dTheta;

      for(uIndex=0; uIndex<uNumVertex; uIndex++)
      {
        pvVertex=v3iVertex.Next();
        pvTexCoord=v2iTexture.Next();

        invertedWrap.TransformVector( *pvVertex, vTransformedPoint);

        vTransformedPoint.Subtract(vMin);
        vTransformedPoint.Multiply(boxSize);
        pvTexCoord->V() = vTransformedPoint.Z() + 0.01f;

        vTransformedPoint.Subtract(offset);
        vTransformedPoint.Normalize();

        dX=vTransformedPoint.X();
        dY=vTransformedPoint.Y();

        dTheta=(atan2(dX,dY))/(2*IFX_UV_PI) + 0.5;
        pvTexCoord->U() = 1.0f - (F32)dTheta;
      }

      IFXRELEASE(pData);
    }
  }

  if(IFXSUCCESS(rc))
  {
    rMesh.GetUVMapParameters(pParams->uTextureLayer) = *pParams;
    rMesh.UpdateVersionWord(IFX_MESH_RENDER_TC0 + pParams->uTextureLayer);
  }

  return rc;
}
