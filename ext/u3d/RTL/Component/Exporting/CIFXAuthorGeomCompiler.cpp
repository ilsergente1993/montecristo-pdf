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

#include "CIFXAuthorGeomCompiler.h"
#include "IFXCoreCIDs.h"
#include "IFXCheckX.h"
#include "IFXAutoRelease.h"
#include "IFXExportingCIDs.h"

class CIFXAuthorGeomCompilerProgress : public IFXProgressCallback
{
public:
	CIFXAuthorGeomCompilerProgress()
	{
		m_pGeomCompiler = NULL;
		m_pProgressCallback = NULL;
		m_LastStepProgress = 0.0f;
		m_CurStepRange = 0.0f;
		m_CurMaxStep = 0.0f;
		m_CurStep = 0.0f;
	};

	void Initialize(CIFXAuthorGeomCompiler* pInGeomCompiler)
	{
		m_pGeomCompiler = pInGeomCompiler;
		if( m_pGeomCompiler->m_pParams->pProgressCallback)
		{
			m_pProgressCallback = m_pGeomCompiler->m_pParams->pProgressCallback;
			m_pProgressCallback->InitializeProgress(1.0f);
		}
		m_LastStepProgress = 0.0f;
		m_CurStepRange = 0.0f;
		m_CurMaxStep = 0.0f;
		m_CurStep = 0.0f;
	};

	void NextStep(F32 in_Range)
	{
		IFXASSERT(in_Range <= 1.0f);
		m_LastStepProgress = m_LastStepProgress + m_CurStepRange;
		m_CurStepRange = in_Range;
	};

	void IFXAPI	InitializeProgress( F32 in_Max )
	{
		m_CurMaxStep = in_Max;
	};

	BOOL IFXAPI	UpdateProgress( F32 pInrogress)
	{
		IFXASSERT(pInrogress <= m_CurMaxStep);
		if(m_pProgressCallback)
		{
			return m_pProgressCallback->UpdateProgress(m_LastStepProgress +
				((pInrogress/m_CurMaxStep) * m_CurStepRange));
		}
		return TRUE;
	};

private:
	CIFXAuthorGeomCompiler* m_pGeomCompiler;
	IFXProgressCallback* m_pProgressCallback;

	F32 m_LastStepProgress;
	F32 m_CurStepRange;
	F32 m_CurMaxStep;
	F32 m_CurStep;
};

IFXRESULT IFXAPI_CALLTYPE CIFXAuthorGeomCompiler_Factory( IFXREFIID interfaceId,
										 void**   ppInterface )
{
	IFXRESULT result;

	if ( ppInterface )
	{

		CIFXAuthorGeomCompiler  *pComponent = new CIFXAuthorGeomCompiler;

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

CIFXAuthorGeomCompiler::CIFXAuthorGeomCompiler()
{
	m_pSceneGraph = NULL;
	m_pParams = NULL;
	m_refCount = 0;
}

CIFXAuthorGeomCompiler::~CIFXAuthorGeomCompiler()
{
	IFXRELEASE(m_pSceneGraph);
}

U32 CIFXAuthorGeomCompiler::AddRef()
{
	return ++m_refCount;
}

U32 CIFXAuthorGeomCompiler::Release()
{
	if ( !( --m_refCount ) )
	{

		delete this;

		return 0;
	}

	return m_refCount;
}

IFXRESULT CIFXAuthorGeomCompiler::QueryInterface( IFXREFIID interfaceId,
												 void** ppInterface )
{
	IFXRESULT result = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXAuthorGeomCompiler )
		{
			*ppInterface = ( IFXAuthorGeomCompiler* ) this;
			this->AddRef();
		}
		else if ( interfaceId == IID_IFXUnknown )
		{
			*ppInterface = ( IFXUnknown* ) this;
			this->AddRef();
		}
		else
		{
			*ppInterface = NULL;
			result = IFX_E_UNSUPPORTED;
		}
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXAuthorGeomCompiler::SetSceneGraph(IFXSceneGraph* pInSceneGraph)
{
	IFXRESULT result = IFX_OK;

	if(IFXSUCCESS(result))
	{
		if (m_pSceneGraph)
			IFXRELEASE(m_pSceneGraph);

		m_pSceneGraph = pInSceneGraph;
		m_pSceneGraph->AddRef();
	}

	return result;

}

static IFXAuthorGeomCompilerParams s_Params;

IFXRESULT CIFXAuthorGeomCompiler::Compile(IFXString& rName,
										  IFXAuthorMesh* pInMesh,
										  IFXAuthorCLODResource** ppOutResource,
										  BOOL forceCompress,
										  IFXAuthorGeomCompilerParams* pInParams)
{
	IFXRESULT			result = IFX_OK;
	IFXAuthorMesh*		pScrubbedMesh = NULL;
	IFXAuthorCLODMesh*	pCLODMesh = NULL;
	IFXAuthorCLODResource*	pResource = NULL;
	CIFXAuthorGeomCompilerProgress Progress;
	IFXAuthorMeshMap*	pMasterAuthorMeshMap = NULL;
	IFXMeshMap*			pMeshMap = NULL;

	m_pParams = pInParams;

	if (!m_pParams)
	{
		m_pParams = &s_Params;
	}

	result = IFXCreateComponent(
						CID_IFXMeshMap, IID_IFXMeshMap, (void**)&pMeshMap);

	if(pMeshMap && IFXSUCCESS(result))
	{
		result = pMeshMap->Allocate(pInMesh);
	}

	Progress.Initialize(this);

	if(IFXSUCCESS(result))
	{
		result = IFXCreateComponent(
						CID_IFXAuthorMeshMap, IID_IFXAuthorMeshMap,
						(void**)&pMasterAuthorMeshMap);
	}

	if(IFXSUCCESS(result))
	{
		result = pMasterAuthorMeshMap->Allocate(pInMesh);
	}

	if(IFXSUCCESS(result))
	{
		if(m_pParams->bScrub)
		{
			IFXAuthorMeshScrub* pScrubber = NULL;
			IFXAuthorMeshMap* pScrubMap = NULL;

			if(IFXSUCCESS(result))
			{
				result = IFXCreateComponent(
								CID_IFXAuthorMeshScrub, IID_IFXAuthorMeshScrub,
								(void**)&pScrubber);
			}

			if(IFXSUCCESS(result))
			{
				Progress.NextStep(0.25f);
				result = pScrubber->Scrub(
										pInMesh, &pScrubbedMesh,
										&pScrubMap, &(m_pParams->ScrubParams),
										&Progress);
			}

			if (pScrubMap && IFXSUCCESS(result))
			{
				result = pMasterAuthorMeshMap->Concatenate(pScrubMap);
			}

			IFXRELEASE(pScrubber);
			IFXRELEASE(pScrubMap);
		}
		else
		{
			result = pInMesh->Copy(IID_IFXAuthorMesh, (void**)&pScrubbedMesh);
		}
	}

	if(IFXSUCCESS(result))
	{
		if(m_pParams->bCLOD)
		{
			IFXAuthorCLODGen* pCLODGen = NULL;
			IFXAuthorMeshMap* pCLODMap = NULL;

			result = IFXCreateComponent(
							CID_IFXAuthorCLODGen, IID_IFXAuthorCLODGen,
							(void**)&pCLODGen);

			if(IFXSUCCESS(result))
			{
				IFXAuthorCLODMesh* pScrubCLODMesh = NULL;

				result = pScrubbedMesh->QueryInterface(
											IID_IFXAuthorCLODMesh,
											(void**)&pScrubCLODMesh);
				Progress.NextStep(0.65f);

				if( IFXSUCCESS( result ) )
				{
					pScrubCLODMesh->SetMaxResolution(
										pScrubCLODMesh->GetFinalMaxResolution() );

					result = pCLODGen->Generate(
										&m_pParams->CLODParams, &Progress,
										pScrubCLODMesh, &pCLODMesh, &pCLODMap);

					IFXRELEASE(pScrubCLODMesh);
				}
			}

			if (pCLODMap && IFXSUCCESS(result))
			{
				result = pMasterAuthorMeshMap->Concatenate(pCLODMap);
			}

			IFXRELEASE(pCLODMap);
			IFXRELEASE(pCLODGen);
		}
		else
		{

			IFXAuthorMesh* pMesh = NULL;
			result = pScrubbedMesh->Copy(IID_IFXAuthorMesh,(void**)&pMesh);
			if(IFXSUCCESS(result))
			{
				IFXRELEASE(pCLODMesh);
				result = pMesh->QueryInterface(
									IID_IFXAuthorCLODMesh, (void**)&pCLODMesh);
			}
			IFXRELEASE(pMesh);

			if(IFXSUCCESS(result))
			{
				U32 finMaxRes = pCLODMesh->GetFinalMaxResolution();
				pCLODMesh->SetMaxResolution( finMaxRes );
				pCLODMesh->SetMinResolution( finMaxRes );
			}
		}
	}

	if(IFXSUCCESS(result))
	{
		result = IFXCreateComponent(
						CID_IFXAuthorCLODResource, IID_IFXAuthorCLODResource,
						(void**)&pResource);
	}

	if(IFXSUCCESS(result))
	{
		result = pResource->SetSceneGraph(m_pSceneGraph);
	}

	if(IFXSUCCESS(result))
	{
		if(m_pParams->bCompressSettings)
		{
			try
			{
				if(m_pParams->CompressParams.bSetMinimumResolution)
				{
					U32 uTemp =
						pCLODMesh->SetMinResolution(
										m_pParams->CompressParams.uMinimumResolution);

					if (m_pParams->CompressParams.uMinimumResolution < 3)
					{
						if (uTemp != 0)
						{
							IFXCHECKX(IFX_E_UNDEFINED);
						}
					}
					else
					{

						;
					}
				}
			}
			catch(IFXException e)
			{
				result = e.GetIFXResult();
			}
		}
	}

	if(IFXSUCCESS(result))
	{
		result = pResource->SetAuthorMesh(pCLODMesh);
	}

	if (IFXSUCCESS(result))
	{
		result = pMeshMap->PopulateMeshMap(pMasterAuthorMeshMap);
	}

	if(IFXSUCCESS(result))
	{
		result = pResource->SetAuthorMeshMap(pMeshMap);
	}

	if(IFXSUCCESS(result))
	{
		if(m_pParams->bCompressSettings)
		{
			try
			{
				if(m_pParams->CompressParams.bSetDefaultQuality)
				{
					pResource->SetQualityFactorX(
									m_pParams->CompressParams.uDefaultQuality,
									IFXMarkerX::ALL);
				}
				if(m_pParams->CompressParams.bSetPositionQuality)
				{
					pResource->SetQualityFactorX(
									m_pParams->CompressParams.uPositionQuality,
									IFXMarkerX::POSITION_QUALITY);
				}
				if(m_pParams->CompressParams.bSetTexCoordQuality)
				{
					pResource->SetQualityFactorX(
									m_pParams->CompressParams.uTexCoordQuality,
									IFXMarkerX::TEXCOORD_QUALITY);
				}
				if(m_pParams->CompressParams.bSetNormalQuality)
				{
					pResource->SetQualityFactorX(
									m_pParams->CompressParams.uNormalQuality,
									IFXMarkerX::NORMAL_QUALITY );
				}
				if(m_pParams->CompressParams.bSetDiffuseQuality)
				{
					pResource->SetQualityFactorX(
									m_pParams->CompressParams.uDiffuseQuality,
									IFXMarkerX::DIFFUSE_QUALITY );
				}
				if(m_pParams->CompressParams.bSetSpecularQuality)
				{
					pResource->SetQualityFactorX(
									m_pParams->CompressParams.uSpecularQuality,
									IFXMarkerX::SPECULAR_QUALITY );
				}

				if(m_pParams->CompressParams.bSetNormalCreaseParameter)
				{
					pResource->SetNormalCreaseParameter(
									m_pParams->CompressParams.fNormalCreaseParameter);
				}
				if(m_pParams->CompressParams.bSetNormalUpdateParameter)
				{
					pResource->SetNormalUpdateParameter(
									m_pParams->CompressParams.fNormalUpdateParameter);
				}
				if(m_pParams->CompressParams.bSetNormalTolerance)
				{
					pResource->SetNormalTolerance(
									m_pParams->CompressParams.fNormalTolerance);
				}

				if(m_pParams->CompressParams.bSetStreamingPriority)
				{
					pResource->SetPriority(
									m_pParams->CompressParams.uStreamingPriority);
				}

				if(m_pParams->CompressParams.bSetExcludeNormals)
				{
					pResource->SetExcludeNormals(
									m_pParams->CompressParams.bExcludeNormals);
				}
			}
			catch(IFXException e)
			{
				result = e.GetIFXResult();
			}
		}
	}

	if(IFXSUCCESS(result))
	{
		Progress.NextStep(0.10f);

	}

	if( IFXSUCCESS(result) && forceCompress )
	{
		try
		{

			IFXDECLARELOCAL(IFXDataBlockQueueX,pDataBlockQueueX);
			IFXCHECKX(IFXCreateComponent(
							CID_IFXDataBlockQueueX,
							IID_IFXDataBlockQueueX,
							(void**)&pDataBlockQueueX));

			IFXDECLARELOCAL(IFXEncoderX,pEncoderX);
			pResource->GetEncoderX(pEncoderX);

			pEncoderX->EncodeX(rName,*pDataBlockQueueX);

			IFXCHECKX(pResource->BuildDataBlockQueue());
			IFXDECLARELOCAL(IFXDataBlockQueueX,pResourceDataBlockQueueX);
			pResource->GetDataBlockQueueX(pResourceDataBlockQueueX);

			BOOL bDone = FALSE;
			while(!bDone)
			{
				IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
				pDataBlockQueueX->GetNextBlockX(pDataBlockX,bDone);
				if(pDataBlockX) {
					pResourceDataBlockQueueX->AppendBlockX(*pDataBlockX);
				}
			}

		}
		catch(IFXException e)
		{
			result = e.GetIFXResult();
		}
	}

	if(IFXSUCCESS(result))
	{
		*ppOutResource = pResource;
	}
	else
	{
		IFXRELEASE(pResource);
	}

	IFXRELEASE(pMasterAuthorMeshMap);
	IFXRELEASE(pMeshMap);
	IFXRELEASE(pScrubbedMesh);
	IFXRELEASE(pCLODMesh);

	return result;

}

IFXRESULT CIFXAuthorGeomCompiler::Recompile(IFXAuthorCLODResource* pInResource,
											IFXAuthorMeshMap* pInMeshMap,
											IFXAuthorMeshMap** ppOutMeshMap)
{
	IFXRESULT result = IFX_OK;

	if(IFXSUCCESS(result))
	{
	}

	return result;
}
