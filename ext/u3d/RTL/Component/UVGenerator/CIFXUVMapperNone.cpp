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

#include "CIFXUVMapperNone.h"
#include "IFXSceneGraph.h"
#include "IFXPalette.h"
#include "IFXLightSet.h"
#include "IFXLight.h"

CIFXUVMapperNone::CIFXUVMapperNone(BOOL bNeedTexCoords)
: m_bNeedTexCoords(bNeedTexCoords)
{
	m_uRefCount=0;
}

CIFXUVMapperNone::~CIFXUVMapperNone()
{
}

U32 CIFXUVMapperNone::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXUVMapperNone::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXUVMapperNone::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXUVMapper || interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXUVMapper* ) this;
		else
		{
			*ppInterface = NULL;

			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			( ( IFXUnknown* ) *ppInterface )->AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT IFXAPI_CALLTYPE CIFXUVMapperNone_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT	result;

	if ( ppInterface )
	{

		CIFXUVMapperNone	*pComponent	= new CIFXUVMapperNone;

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

IFXRESULT CIFXUVMapperNone::Apply(IFXMesh& rMesh,
								  IFXUVMapParameters* pMapParams,
								  IFXMatrix4x4* pModelMatrix,
								  IFXMatrix4x4* pViewMatrix,
								  const IFXLightSet* pLightSet)
{
	IFXRESULT rc=IFX_OK;

	if(pMapParams==NULL || pViewMatrix==NULL || pLightSet==NULL)
	{
		rc=IFX_E_INVALID_POINTER;
	}

	if(IFXSUCCESS(rc))
	{
		BOOL bRebuildMesh=IFX_FALSE;
		IFXVertexAttributes iAttributes;

		iAttributes=rMesh.GetAttributes();
		U32 nPreviousTextureLayers = iAttributes.m_uData.m_uNumTexCoordLayers;

		if(m_bNeedTexCoords == FALSE)
		{
			if(nPreviousTextureLayers == 0)
			{
				bRebuildMesh = IFX_TRUE;
				iAttributes.m_uData.m_uNumTexCoordLayers = 1;
			}
		}
		else if(iAttributes.m_uData.m_uNumTexCoordLayers < (pMapParams->uTextureLayer+1))
		{
			bRebuildMesh=IFX_TRUE;
			iAttributes.m_uData.m_uNumTexCoordLayers=(pMapParams->uTextureLayer+1);
		}

		if(bRebuildMesh==IFX_TRUE)
		{

			if(IFXSUCCESS(rc))
			{

				U32 numVerts = rMesh.GetNumVertices();
				U32 numFaces = rMesh.GetNumFaces();
				U32 maxNumVerts = rMesh.GetMaxNumVertices();
				U32 maxNumFaces = rMesh.GetMaxNumFaces();

				rc = rMesh.Allocate(iAttributes,
					maxNumVerts,
					maxNumFaces);

				if( maxNumVerts > numVerts )
					rMesh.SetNumVertices( numVerts );
				if( maxNumFaces > numFaces )
					rMesh.SetNumFaces( numFaces );

				if(IFXSUCCESS(rc))
				{
					IFXVector2Iter UVSourceIter;
					rMesh.GetTexCoordIter(UVSourceIter, 0);

					if(0 == nPreviousTextureLayers)
					{

						IFXVector2* pvTC = 0;
						U32 i;
						for( i = 0 ; i < rMesh.GetMaxNumVertices(); i++)
						{
							pvTC = UVSourceIter.Next();
							pvTC->U() = 0;
							pvTC->V() = 0;
						}
						UVSourceIter.PointAt(0);
					}

					IFXVector2Iter UVDestIter[IFX_MAX_TEXUNITS];
					U32 layer;
					for( layer = nPreviousTextureLayers;
						 layer < iAttributes.m_uData.m_uNumTexCoordLayers;
						 layer++ )
					{
						rMesh.GetTexCoordIter((UVDestIter[layer]), layer);
					}

					IFXVector2* pvTexCoord;
					U32	uNumVertex = rMesh.GetMaxNumVertices();
					U32	uIndex;
					for(uIndex=0; uIndex<uNumVertex; uIndex++)
					{
						pvTexCoord = UVSourceIter.Next();
						for( layer = nPreviousTextureLayers;
							 layer < iAttributes.m_uData.m_uNumTexCoordLayers;
							 layer++ )
							*UVDestIter[layer].Next() = *pvTexCoord;
					}
				}
			}
		}
	}

	if(IFXSUCCESS(rc))
	{
		if(NeedToMap(rMesh, pMapParams))
		{
			rc=Map(rMesh, pMapParams, pModelMatrix, pViewMatrix, pLightSet);
		}
	}

	return rc;
}

IFXRESULT CIFXUVMapperNone::Map(IFXMesh& rMesh,
								IFXUVMapParameters* pMapParams,
								IFXMatrix4x4* pModelMatrix,
								IFXMatrix4x4* pViewMatrix,
								const IFXLightSet* pLightSet )
{
	return IFX_OK;
}

BOOL CIFXUVMapperNone::NeedToMap(IFXMesh& rMesh, IFXUVMapParameters* pMapParams)
{
	BOOL bRet = FALSE;

	IFXMeshAttributes eRenderTCs = rMesh.GetRenderTexCoordsInUse();
	if(eRenderTCs[IFX_MESH_RENDER_TC0 + pMapParams->uTextureLayer])
	{

		eRenderTCs.reset(IFX_MESH_RENDER_TC0 + pMapParams->uTextureLayer);
		rMesh.SetRenderTexCoordsInUse(eRenderTCs);
	}

	return bRet;
}

IFXLight* CIFXUVMapperNone::GetClosestLight(const IFXLightSet* pLightSet)
{
	IFXLight* pLight = 0;
	I32 closestIndex = -1;
	U32 lightInstance;

	U32 iLightIndex;
	for( iLightIndex = 0; iLightIndex < pLightSet->GetNumLights(); iLightIndex++)
	{
		IFXLight *curLight = NULL;
		pLightSet->GetLight(iLightIndex, curLight, lightInstance);
		U32 lightType = (U32)-1;
		if( curLight )
		{
			IFXLightResource *pLR = curLight->GetLightResource();
			if( NULL != pLR )
				lightType = pLR->GetType();
			IFXRELEASE( pLR );
		}
		IFXRELEASE(curLight);

		if(lightType != IFXLightResource::AMBIENT)
		{
			closestIndex = iLightIndex;
			break;
		}
	}

	if(closestIndex >= 0)
	{
		pLightSet->GetLight(closestIndex, pLight, lightInstance);
	}

	return pLight;
}
