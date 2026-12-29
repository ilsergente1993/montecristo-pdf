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
//
//  CIFXAuthorCLODEncoderX.cpp
//
//  DESCRIPTION
//
//  NOTES
//
//***************************************************************************

#include "CIFXAuthorCLODEncoderX.h"
#include "IFXCoreCIDs.h"
#include "IFXExportingCIDs.h"
#include "IFXBitStreamCompressedX.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXMetaDataX.h"
#include "IFXAutoRelease.h"
#include "IFXAuthorMeshScrub.h"
#include "IFXAuthorMeshMap.h"
#include "IFXSkeleton.h"

#include "IFXAuthorGeomCompiler.h"

const U32 CIFXAuthorCLODEncoderX::m_puNumResChangesPerGeomBlock[] = { 255, 255, 511, 1023, 2047 };
const U32 CIFXAuthorCLODEncoderX::m_uNumGeomBlockResChanges = sizeof(m_puNumResChangesPerGeomBlock) / sizeof(m_puNumResChangesPerGeomBlock[0]);

U32 CIFXAuthorCLODEncoderX::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXAuthorCLODEncoderX::Release()
{
	if (1 == m_uRefCount) {
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXAuthorCLODEncoderX::QueryInterface( IFXREFIID interfaceId,
												 void** ppInterface)
{
	IFXRESULT result  = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXEncoderX )
		{
			*ppInterface = ( IFXEncoderX* )this;
		}
		else if ( interfaceId == IID_IFXUnknown )
		{
			*ppInterface = ( IFXUnknown* ) this;
		}
		else
		{
			*ppInterface = NULL;
			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

void CIFXAuthorCLODEncoderX::SetObjectX(IFXUnknown &rObject)
{

	IFXRELEASE(m_pAuthorCLODResource);

	IFXCHECKX(rObject.QueryInterface(IID_IFXAuthorCLODResource,(void**)&m_pAuthorCLODResource));

	return;
}

void CIFXAuthorCLODEncoderX::InitializeX(IFXCoreServices &rCoreServices)
{

	rCoreServices.AddRef();
	IFXRELEASE(m_pCoreServices);
	m_pCoreServices = &rCoreServices;
}

void CIFXAuthorCLODEncoderX::EncodeX(IFXString &rName, IFXDataBlockQueueX &rDataBlockQueue, F64 units)
{

	if(NULL == m_pAuthorCLODResource)
	{
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	if( units > 0.0f )
		m_unitScale = units;

	IFXDECLARELOCAL(IFXDataBlockQueueX,pResourceDataBlockQueueX);
	m_pAuthorCLODResource->GetDataBlockQueueX( pResourceDataBlockQueueX );

	if ( pResourceDataBlockQueueX )
	{

		IFXDECLARELOCAL(IFXDataBlockQueueX,pCopyOfResourceQueueX);
		pResourceDataBlockQueueX->CopyX( pCopyOfResourceQueueX );

		BOOL bDone = FALSE;
		while ( FALSE == bDone )
		{

			IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
			pCopyOfResourceQueueX->GetNextBlockX( pDataBlockX, bDone );

			if(pDataBlockX)
			{
				rDataBlockQueue.AppendBlockX( *pDataBlockX );
			}
		}
	}

	else
	{

		{
			IFXASSERT(m_pAuthorCLODResource);
			IFXDECLARELOCAL(IFXMarkerX,pMarker);
			IFXCHECKX(m_pAuthorCLODResource->QueryInterface(IID_IFXMarkerX,(void**)&pMarker));
			m_uPriorityIncrement = pMarker->GetPriority();
		}

		IFXVector3 scale;
		const IFXMatrix4x4 &matrix = m_pAuthorCLODResource->GetTransform();
		matrix.CalcTRS( NULL, NULL, &scale );
		IFXCHECKX(m_pAuthorCLODResource->GetAuthorMesh(m_pOriginalAuthorCLODMesh));

		IFXCHECKX_RESULT( m_pOriginalAuthorCLODMesh, IFX_E_INVALID_POINTER );

		if( scale.X() != 1.0f || scale.Y() != 1.0f || scale.Z() != 1.0f || m_unitScale != 1.0f )
		{
			m_pOriginalAuthorCLODMesh->Lock();

			IFXVector3* pPositions = NULL;
			const IFXAuthorMeshDesc* pMaxMeshDesc = NULL;

			pMaxMeshDesc = m_pOriginalAuthorCLODMesh->GetMaxMeshDesc();
			if( NULL == pMaxMeshDesc )
				IFXCHECKX( IFX_E_NOT_INITIALIZED );

			U32 i, positionCnt = pMaxMeshDesc->NumPositions;

			IFXCHECKX( m_pOriginalAuthorCLODMesh->GetPositions( &pPositions ) );

			if( m_unitScale == 1.0f )
			{
				for( i = 0; i < positionCnt; i++ )
				{
					pPositions[i].Multiply( scale );
				}
			}
			else
			{
				F32 invScale = 1.0f/(F32)m_unitScale;

				if( scale.X() != 1.0f || scale.Y() != 1.0f || scale.Z() != 1.0f )
				{
					for( i = 0; i < positionCnt; i++ )
					{
						pPositions[i].Multiply( scale );
						pPositions[i].Scale( invScale );
					}
				}
				else
				{
					for( i = 0; i < positionCnt; i++ )
					{
						pPositions[i].Scale( invScale );
					}
				}
			}

			m_pOriginalAuthorCLODMesh->Unlock();
		}

		IFXDECLARELOCAL(IFXMeshMap,pMeshMap);
		m_pAuthorCLODResource->GetAuthorMeshMap( &pMeshMap );

		if( NULL == pMeshMap )
		{

			IFXDECLARELOCAL(IFXAuthorGeomCompiler,pAGC);
			IFXDECLARELOCAL(IFXAuthorCLODResource,pACR);
			IFXCHECKX(IFXCreateComponent( CID_IFXAuthorGeomCompiler, IID_IFXAuthorGeomCompiler, (void **)&pAGC ));
			IFXDECLARELOCAL(IFXSceneGraph,pSG);
			IFXCHECKX( m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pSG ) );
			IFXCHECKX( pAGC->SetSceneGraph( pSG ) );
			IFXCHECKX( pAGC->Compile( rName, m_pOriginalAuthorCLODMesh, &pACR, FALSE ) );

			IFXCHECKX( pACR->GetAuthorMeshMap( &pMeshMap ) );
		}

		CalculateQuantizationFactorsX();

		PrepareForMakingBlocksX();

		MakeAuthorCLODDeclarationBlockX(rName, rDataBlockQueue);

		MakeAuthorCLODStaticGeometryBlockX(rName, rDataBlockQueue, *pMeshMap);

		MakeAuthorCLODProgressiveGeometryBlocksX(rName, rDataBlockQueue, pMeshMap);

		IFXCHECKX(m_pAuthorCLODResource->SetAuthorMeshMap( pMeshMap ));

		if( scale.X() != 1.0f || scale.Y() != 1.0f || scale.Z() != 1.0f || m_unitScale != 1.0f )
		{
			m_pOriginalAuthorCLODMesh->Lock();

			if( scale.X() == 0.0f || scale.Y() == 0.0f || scale.Z() == 0.0f )
				IFXCHECKX( IFX_E_BAD_PARAM );

            IFXVector3 invScale = scale.Reciprocate();
			IFXVector3* pPositions = NULL;
			const IFXAuthorMeshDesc* pMaxMeshDesc = NULL;

			pMaxMeshDesc = m_pOriginalAuthorCLODMesh->GetMaxMeshDesc();
			if( NULL == pMaxMeshDesc )
				IFXCHECKX( IFX_E_NOT_INITIALIZED );

			U32 i, positionCnt = pMaxMeshDesc->NumPositions;

			IFXCHECKX( m_pOriginalAuthorCLODMesh->GetPositions( &pPositions ) );

			if( m_unitScale == 1.0f )
			{
				for( i = 0; i < positionCnt; i++ )
				{
					pPositions[i].Multiply( invScale );
				}
			}
			else if( scale.X() != 1.0f || scale.Y() != 1.0f || scale.Z() != 1.0f )
			{
				for( i = 0; i < positionCnt; i++ )
				{
					pPositions[i].Multiply( invScale );
					pPositions[i].Scale( (F32)m_unitScale );
				}
			}
			else
			{
				for( i = 0; i < positionCnt; i++ )
				{
					pPositions[i].Scale( (F32)m_unitScale );
				}
			}

			m_pOriginalAuthorCLODMesh->Unlock();
		}

	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXAuthorCLODEncoderX_Factory(IFXREFIID interfaceId, void** ppInterface)
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		CIFXAuthorCLODEncoderX *pComponent  = new CIFXAuthorCLODEncoderX;

		if ( pComponent ) {
			pComponent->AddRef();
			rc = pComponent->QueryInterface( interfaceId, ppInterface );
			pComponent->Release();
		} else {
			rc = IFX_E_OUT_OF_MEMORY;
		}
	} else {
		rc = IFX_E_INVALID_POINTER;
	}

	return rc;
}

CIFXAuthorCLODEncoderX::CIFXAuthorCLODEncoderX() :
IFXDEFINEMEMBER(m_pCoreServices),
IFXDEFINEMEMBER(m_pAuthorCLODResource),
IFXDEFINEMEMBER(m_pOriginalAuthorCLODMesh),
IFXDEFINEMEMBER(m_pReconstructedAuthorCLODMesh)
{
	m_uRefCount = 0;
	m_uPriorityIncrement = 0;
	m_uPriorityCurrent = 0;

	m_fQuantPosition = 1.0f;
	m_fQuantNormal = 1.0f;
	m_fQuantTexCoord = 1.0f;
	m_fInverseQuantPosition = 1.0f;
	m_fInverseQuantNormal = 1.0f;
	m_fInverseQuantTexCoord = 1.0f;

	m_fNormalCreaseParameter = 0.90f;
	m_fNormalUpdateParameter = -0.50f;
	m_fNormalTolerance = 0.985f;

	m_unitScale = 1.0f;
}

CIFXAuthorCLODEncoderX::~CIFXAuthorCLODEncoderX()
{

}

void CIFXAuthorCLODEncoderX::CalculateQuantizationFactorsX()
{
	U32 uQualityFactor = 1000;

	m_pAuthorCLODResource->GetQualityFactorX(uQualityFactor,IFXAuthorCLODResource::POSITION_QUALITY);
	if(1000 == uQualityFactor) {
		m_fQuantPosition = (F32) pow(2.0,18.0);
	} else {
		m_fQuantPosition = (F32) pow(1.0076537604105041221998506395494,uQualityFactor+545.0);
	}

	const IFXAuthorMeshDesc* pAuthorMeshDesc = m_pOriginalAuthorCLODMesh->GetMaxMeshDesc();
	IFXASSERT(pAuthorMeshDesc);
	IFXASSERT(pAuthorMeshDesc->NumPositions > 0);
	IFXCHECKX(m_pOriginalAuthorCLODMesh->Lock());
	{
		IFXVector3* pPosition = NULL;
		IFXCHECKX(m_pOriginalAuthorCLODMesh->GetPositions(&pPosition));

		IFXVector3 vMin(pPosition[0]), vMax(pPosition[0]);
		U32 i = 0;
		U32 uNumPositions = pAuthorMeshDesc->NumPositions;
		for(i = 1; i < uNumPositions ; i++) {
			vMin.X() += (pPosition[i].X() - vMin.X()) * (pPosition[i].X() < vMin.X());
			vMin.Y() += (pPosition[i].Y() - vMin.Y()) * (pPosition[i].Y() < vMin.Y());
			vMin.Z() += (pPosition[i].Z() - vMin.Z()) * (pPosition[i].Z() < vMin.Z());
			vMax.X() += (pPosition[i].X() - vMax.X()) * (pPosition[i].X() > vMax.X());
			vMax.Y() += (pPosition[i].Y() - vMax.Y()) * (pPosition[i].Y() > vMax.Y());
			vMax.Z() += (pPosition[i].Z() - vMax.Z()) * (pPosition[i].Z() > vMax.Z());
		}
		IFXVector3 vCenter(vMin);
		vCenter.Add(vMax);
		vCenter.Scale(0.5f);

		F32 fRadiusSquared = 0.0f;
		F32 fDistanceSquared = 0.0f;
		for(i=0; i < uNumPositions; i++) {
			fDistanceSquared = vCenter.CalcDistanceSquaredFrom(pPosition[i]);
			fRadiusSquared += (fDistanceSquared - fRadiusSquared) * (fDistanceSquared > fRadiusSquared);
		}

		if(fRadiusSquared > 0.0f) {
			m_fQuantPosition /= sqrtf(fRadiusSquared);
		}

		{

			F32 fMaxPositionCoordinate;
			fMaxPositionCoordinate = IFXMAX(fabs(vMax.X()),fabs(vMax.Y()));
			fMaxPositionCoordinate = IFXMAX(fMaxPositionCoordinate,fabs(vMax.Z()));
			fMaxPositionCoordinate = IFXMAX(fMaxPositionCoordinate,fabs(vMin.X()));
			fMaxPositionCoordinate = IFXMAX(fMaxPositionCoordinate,fabs(vMin.Y()));
			fMaxPositionCoordinate = IFXMAX(fMaxPositionCoordinate,fabs(vMin.Z()));

			F32 fLimit = (F32) (0xFFFFFE00);
			F32 fMaxQuantPosition = fLimit / fMaxPositionCoordinate;

			m_fQuantPosition = IFXMIN(m_fQuantPosition,fMaxQuantPosition);
		}
	}
	IFXCHECKX(m_pOriginalAuthorCLODMesh->Unlock());

	m_pAuthorCLODResource->GetQualityFactorX(uQualityFactor,IFXAuthorCLODResource::NORMAL_QUALITY);
	if(1000 == uQualityFactor) {
		m_fQuantNormal = (F32) pow(2.0,14.0);
	} else {
		m_fQuantNormal = (F32) pow(1.0048638204237854409678879459798,uQualityFactor+857.0);
	}

	m_pAuthorCLODResource->GetQualityFactorX(uQualityFactor,IFXAuthorCLODResource::TEXCOORD_QUALITY);
	if(1000 == uQualityFactor) {
		m_fQuantTexCoord = (F32) pow(2.0,14.0);
	} else {
		m_fQuantTexCoord = (F32) pow(1.0048638204237854409678879459798,uQualityFactor+857.0);
	}

	m_pAuthorCLODResource->GetQualityFactorX(uQualityFactor,IFXAuthorCLODResource::DIFFUSE_QUALITY);
	if(1000 == uQualityFactor) {
		m_fQuantDiffuseColor = (F32) pow(2.0,14.0);
	} else {
		m_fQuantDiffuseColor = (F32) pow(1.0022294514890519310704865897552,uQualityFactor+1741.0);
	}

	m_pAuthorCLODResource->GetQualityFactorX(uQualityFactor,IFXAuthorCLODResource::SPECULAR_QUALITY);
	if(1000 == uQualityFactor) {
		m_fQuantSpecularColor = (F32) pow(2.0,14.0);
	} else {
		m_fQuantSpecularColor = (F32) pow(1.0022294514890519310704865897552,uQualityFactor+1741.0);
	}

	m_fInverseQuantPosition = (F32) 1.0 / m_fQuantPosition;
	m_fInverseQuantNormal = (F32) 1.0 / m_fQuantNormal;
	m_fInverseQuantTexCoord = (F32) 1.0 / m_fQuantTexCoord;
	m_fInverseQuantDiffuseColor = (F32) 1.0 /m_fQuantDiffuseColor;
	m_fInverseQuantSpecularColor = (F32) 1.0 /m_fQuantSpecularColor;
}

void CIFXAuthorCLODEncoderX::PrepareForMakingBlocksX()
{

	const IFXAuthorMeshDesc* pMaxMeshDescription = m_pOriginalAuthorCLODMesh->GetMaxMeshDesc();
	U32 maxRes = m_pOriginalAuthorCLODMesh->GetMaxResolution();
	U32 minRes = m_pOriginalAuthorCLODMesh->GetMinResolution();

	IFXASSERT(pMaxMeshDescription);

	{
		IFXAuthorMeshDesc samdMaxMeshDescription = *pMaxMeshDescription;
		IFXRELEASE(m_pReconstructedAuthorCLODMesh);
		IFXCHECKX(IFXCreateComponent(CID_IFXAuthorMesh,IID_IFXAuthorCLODMesh,(void**)&m_pReconstructedAuthorCLODMesh));
		IFXASSERT(m_pReconstructedAuthorCLODMesh);
		IFXCHECKX(m_pReconstructedAuthorCLODMesh->Allocate(&samdMaxMeshDescription));

		IFXCHECKX(m_pReconstructedAuthorCLODMesh->SetMaxResolution(maxRes));
		IFXCHECKX(m_pReconstructedAuthorCLODMesh->SetMinResolution(minRes));
	}

	{
		IFXAuthorMaterial* pAuthorMeshMaterial = NULL;
		IFXCHECKX(m_pOriginalAuthorCLODMesh->Lock());
		IFXCHECKX(m_pOriginalAuthorCLODMesh->GetMaterials(&pAuthorMeshMaterial));
		U32 i = 0;

		{
			IFXAuthorMaterial* pReconstructedAuthorMeshMaterial = NULL;
			CIFXAuthorMeshLocker amlReconstructedAuthorCLODMesh(m_pReconstructedAuthorCLODMesh);
			IFXCHECKX(m_pReconstructedAuthorCLODMesh->GetMaterials(&pReconstructedAuthorMeshMaterial));
			for(i=0; i < pMaxMeshDescription->NumMaterials; i++) {
				pReconstructedAuthorMeshMaterial[i] = pAuthorMeshMaterial[i];
			}
		}

		IFXCHECKX(m_pOriginalAuthorCLODMesh->Unlock());
	}

}

void CIFXAuthorCLODEncoderX::MakeAuthorCLODDeclarationBlockX(IFXString &rName, IFXDataBlockQueueX &rDataBlockQueue)
{

	IFXDECLARELOCAL(IFXBitStreamX,pBitStreamX);
	IFXCHECKX(IFXCreateComponent(CID_IFXBitStreamX,IID_IFXBitStreamX,(void**)&pBitStreamX));
	IFXASSERT(pBitStreamX);

	pBitStreamX->WriteIFXStringX(rName);

	pBitStreamX->WriteU32X(0);

	BOOL bExcludeNormals = FALSE;
	IFXASSERT(m_pAuthorCLODResource);
	m_pAuthorCLODResource->GetExcludeNormals(bExcludeNormals);

	if(bExcludeNormals) {
		pBitStreamX->WriteU32X(1);
	} else {
		pBitStreamX->WriteU32X(0);
	}

	const IFXAuthorMeshDesc* pMaxMeshDescription = m_pReconstructedAuthorCLODMesh->GetMaxMeshDesc();
	IFXASSERT(pMaxMeshDescription);

	pBitStreamX->WriteU32X(pMaxMeshDescription->NumFaces);

	pBitStreamX->WriteU32X(pMaxMeshDescription->NumPositions);

	if(bExcludeNormals) {
		pBitStreamX->WriteU32X(0);
	} else {
		pBitStreamX->WriteU32X(pMaxMeshDescription->NumNormals);
	}

	pBitStreamX->WriteU32X(pMaxMeshDescription->NumDiffuseColors);

	pBitStreamX->WriteU32X(pMaxMeshDescription->NumSpecularColors);

	pBitStreamX->WriteU32X(pMaxMeshDescription->NumTexCoords);

	pBitStreamX->WriteU32X(pMaxMeshDescription->NumMaterials);

	{
		IFXAuthorMaterial* pAuthorMeshMaterial = NULL;
		IFXCHECKX(m_pReconstructedAuthorCLODMesh->Lock());
		IFXCHECKX(m_pReconstructedAuthorCLODMesh->GetMaterials(&pAuthorMeshMaterial));
		U32 i = 0;

		for(i=0; i < pMaxMeshDescription->NumMaterials; i++) {

			U32 uMaterialAttributes = 0;
			if(pAuthorMeshMaterial[i].m_uDiffuseColors) {
				uMaterialAttributes |= 1;
			}
			if(pAuthorMeshMaterial[i].m_uSpecularColors) {
				uMaterialAttributes |= 2;
			}
			pBitStreamX->WriteU32X(uMaterialAttributes);

			pBitStreamX->WriteU32X(pAuthorMeshMaterial[i].m_uNumTextureLayers);

			IFXASSERT(IFX_MAX_TEXUNITS >= pAuthorMeshMaterial[i].m_uNumTextureLayers);
			U32 j = 0;
			for(j = 0; j < pAuthorMeshMaterial[i].m_uNumTextureLayers; j++) {
				pBitStreamX->WriteU32X(pAuthorMeshMaterial[i].m_uTexCoordDimensions[j]);
			}

			pBitStreamX->WriteU32X(pAuthorMeshMaterial[i].m_uOriginalMaterialID);
		}
		IFXCHECKX(m_pReconstructedAuthorCLODMesh->Unlock());
	}

	pBitStreamX->WriteU32X(m_pReconstructedAuthorCLODMesh->GetMinResolution());

	pBitStreamX->WriteU32X(m_pReconstructedAuthorCLODMesh->GetFinalMaxResolution());

	U32 uQualityFactor = 0;

	m_pAuthorCLODResource->GetQualityFactorX(uQualityFactor,IFXAuthorCLODResource::POSITION_QUALITY);
	pBitStreamX->WriteU32X(uQualityFactor);

	m_pAuthorCLODResource->GetQualityFactorX(uQualityFactor,IFXAuthorCLODResource::NORMAL_QUALITY);
	pBitStreamX->WriteU32X(uQualityFactor);

	m_pAuthorCLODResource->GetQualityFactorX(uQualityFactor,IFXAuthorCLODResource::TEXCOORD_QUALITY);
	pBitStreamX->WriteU32X(uQualityFactor);

	pBitStreamX->WriteF32X(m_fInverseQuantPosition);
	pBitStreamX->WriteF32X(m_fInverseQuantNormal);
	pBitStreamX->WriteF32X(m_fInverseQuantTexCoord);
	pBitStreamX->WriteF32X(m_fInverseQuantDiffuseColor);
	pBitStreamX->WriteF32X(m_fInverseQuantSpecularColor);

	m_pAuthorCLODResource->GetNormalCreaseParameter(m_fNormalCreaseParameter);
	pBitStreamX->WriteF32X(m_fNormalCreaseParameter);
	m_pAuthorCLODResource->GetNormalUpdateParameter(m_fNormalUpdateParameter);
	pBitStreamX->WriteF32X(m_fNormalUpdateParameter);
	m_pAuthorCLODResource->GetNormalTolerance(m_fNormalTolerance);
	pBitStreamX->WriteF32X(m_fNormalTolerance);

	U32 uBoneCount = 0;
	IFXSkeleton* pSkeleton = m_pAuthorCLODResource->GetBones();
	IFXRESULT rc = IFX_OK;

	if( pSkeleton )
	{
		while( IFXSUCCESS(rc) )
		{
			IFXBoneInfo boneInfo;
			rc = pSkeleton->GetBoneInfo(uBoneCount,&boneInfo);

			if(IFXSUCCESS(rc))
				uBoneCount++;
		}

		if (IFX_E_INVALID_RANGE == rc)
			rc = IFX_OK;
		else
			throw IFXException( rc );

		pBitStreamX->WriteU32X(uBoneCount);
		IFXString sParentName;
		IFXString sEmpty(L"");

		U32 i;
		if( m_unitScale == 0.0f )
			IFXCHECKX( IFX_E_BAD_PARAM );
		F32 invUnits = 1.0f/(F32)m_unitScale;

		for ( i = 0; i < uBoneCount; i++ )
		{
			IFXBoneInfo boneInfo;
			IFXCHECKX( pSkeleton->GetBoneInfo(i, &boneInfo) );

			pBitStreamX->WriteIFXStringX((boneInfo.stringBoneName));

			if( i > 0 )
				pBitStreamX->WriteIFXStringX(boneInfo.stringParentName);
			else
				pBitStreamX->WriteIFXStringX(sEmpty);

			pBitStreamX->WriteU32X(boneInfo.uBoneAttributes);

			pBitStreamX->WriteF32X(boneInfo.fBoneLength * invUnits);

			pBitStreamX->WriteF32X(boneInfo.v3BoneDisplacement.X() * invUnits);
			pBitStreamX->WriteF32X(boneInfo.v3BoneDisplacement.Y() * invUnits);
			pBitStreamX->WriteF32X(boneInfo.v3BoneDisplacement.Z() * invUnits);

			pBitStreamX->WriteF32X(boneInfo.v4BoneRotation.R());
			pBitStreamX->WriteF32X(boneInfo.v4BoneRotation.G());
			pBitStreamX->WriteF32X(boneInfo.v4BoneRotation.B());
			pBitStreamX->WriteF32X(boneInfo.v4BoneRotation.A());

			if(IFXSKELETON_LINKPRESENT & boneInfo.uBoneAttributes)
			{

				pBitStreamX->WriteU32X(boneInfo.uNumLinks);

				pBitStreamX->WriteF32X(boneInfo.fLinkLength * invUnits);
			}

			if(IFXSKELETON_JOINTPRESENT & boneInfo.uBoneAttributes)
			{

				pBitStreamX->WriteF32X(boneInfo.v2StartJointCenter.U() * invUnits);
				pBitStreamX->WriteF32X(boneInfo.v2StartJointCenter.V() * invUnits);
				pBitStreamX->WriteF32X(boneInfo.v2StartJointScale.U());
				pBitStreamX->WriteF32X(boneInfo.v2StartJointScale.V());

				pBitStreamX->WriteF32X(boneInfo.v2EndJointCenter.U() * invUnits);
				pBitStreamX->WriteF32X(boneInfo.v2EndJointCenter.V() * invUnits);
				pBitStreamX->WriteF32X(boneInfo.v2EndJointScale.U());
				pBitStreamX->WriteF32X(boneInfo.v2EndJointScale.V());
			}

			pBitStreamX->WriteF32X(boneInfo.fRotationConstraintXMax * invUnits);
			pBitStreamX->WriteF32X(boneInfo.fRotationConstraintXMin * invUnits);
			pBitStreamX->WriteF32X(boneInfo.fRotationConstraintYMax * invUnits);
			pBitStreamX->WriteF32X(boneInfo.fRotationConstraintYMin * invUnits);
			pBitStreamX->WriteF32X(boneInfo.fRotationConstraintZMax * invUnits);
			pBitStreamX->WriteF32X(boneInfo.fRotationConstraintZMin * invUnits);
		}
	}
	else
	{
		pBitStreamX->WriteU32X(0);
	}

	IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
	pBitStreamX->GetDataBlockX(pDataBlockX);
	IFXASSERT(pDataBlockX);

	pDataBlockX->SetBlockTypeX( BlockType_GeneratorCLODMeshU3D );

	pDataBlockX->SetPriorityX(0);
	m_uPriorityCurrent += m_uPriorityIncrement;

	IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
	IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
	pDataBlockX->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
	m_pAuthorCLODResource->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
	pBlockMD->AppendX(pObjectMD);

	rDataBlockQueue.AppendBlockX(*pDataBlockX);
}
