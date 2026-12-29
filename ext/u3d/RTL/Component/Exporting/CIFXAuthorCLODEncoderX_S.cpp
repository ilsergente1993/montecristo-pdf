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

#include "CIFXAuthorCLODEncoderX.h"
#include "IFXExportingCIDs.h"
#include "IFXCoreCIDs.h"
#include "IFXBitStreamCompressedX.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXACContext.h"

void CIFXAuthorCLODEncoderX::MakeAuthorCLODStaticGeometryBlockX(IFXString &rName, IFXDataBlockQueueX &rDataBlockQueue, IFXMeshMap &rMeshMap)
{

	IFXASSERT(m_pOriginalAuthorCLODMesh);
	U32 uMinResolution = m_pOriginalAuthorCLODMesh->GetMinResolution();
#ifdef _DEBUG
	U32 uTempResolution =
#endif
		m_pOriginalAuthorCLODMesh->SetResolution(uMinResolution);
	IFXASSERT(uTempResolution == uMinResolution);
	const IFXAuthorMeshDesc* pMinMeshDescription = m_pOriginalAuthorCLODMesh->GetMeshDesc();

	BOOL bExcludeNormals = FALSE;
	IFXASSERT(m_pAuthorCLODResource);
	m_pAuthorCLODResource->GetExcludeNormals(bExcludeNormals);

	m_pReconstructedAuthorCLODMesh->SetMeshDesc( pMinMeshDescription );

	if(uMinResolution > 0)
	{

		IFXDECLARELOCAL(IFXBitStreamCompressedX,pBitStreamX);
		IFXCHECKX(IFXCreateComponent(CID_IFXBitStreamX,IID_IFXBitStreamCompressedX,(void**)&pBitStreamX));
		U32 uProfile;
		m_pCoreServices->GetProfile(uProfile);
		pBitStreamX->SetNoCompressionMode((uProfile & IFXPROFILE_NOCOMPRESSION) ? TRUE : FALSE);

		pBitStreamX->WriteIFXStringX(rName);

		pBitStreamX->WriteU32X( 0 );

		pBitStreamX->WriteU32X(pMinMeshDescription->NumFaces);

		pBitStreamX->WriteU32X(pMinMeshDescription->NumPositions);

		if(bExcludeNormals)
		{
			pBitStreamX->WriteU32X(0);
		}
		else
		{
			pBitStreamX->WriteU32X(pMinMeshDescription->NumNormals);
		}

		pBitStreamX->WriteU32X(pMinMeshDescription->NumDiffuseColors);

		pBitStreamX->WriteU32X(pMinMeshDescription->NumSpecularColors);

		pBitStreamX->WriteU32X(pMinMeshDescription->NumTexCoords);

		U32 uCount;
		IFXCHECKX(m_pOriginalAuthorCLODMesh->Lock());
		IFXCHECKX(m_pReconstructedAuthorCLODMesh->Lock());

		IFXVector3* pPos = NULL;
		m_pOriginalAuthorCLODMesh->GetPositions( &pPos );
		for( uCount = 0; uCount < pMinMeshDescription->NumPositions; uCount++ )
		{
			pBitStreamX->WriteF32X( pPos[ uCount ].X() );
			pBitStreamX->WriteF32X( pPos[ uCount ].Y() );
			pBitStreamX->WriteF32X( pPos[ uCount ].Z() );
			m_pReconstructedAuthorCLODMesh->SetPosition( uCount, &pPos[ uCount ] );
		}

		if(!bExcludeNormals)
		{

			IFXVector3* pNorm;
			m_pOriginalAuthorCLODMesh->GetNormals( &pNorm );
			for( uCount = 0; uCount < pMinMeshDescription->NumNormals; uCount++ )
			{
				pBitStreamX->WriteF32X( pNorm[ uCount ].X() );
				pBitStreamX->WriteF32X( pNorm[ uCount ].Y() );
				pBitStreamX->WriteF32X( pNorm[ uCount ].Z() );
				m_pReconstructedAuthorCLODMesh->SetNormal( uCount, &pNorm[ uCount ] );
			}
		}

		IFXVector4* pDiffColors;

		IFXVector4 color;
		m_pOriginalAuthorCLODMesh->GetDiffuseColors( &pDiffColors );
		for( uCount = 0; uCount < pMinMeshDescription->NumDiffuseColors; uCount++ )
		{
			color = pDiffColors[ uCount ];
			pBitStreamX->WriteF32X( color.B() );
			pBitStreamX->WriteF32X( color.G() );
			pBitStreamX->WriteF32X( color.R() );
			pBitStreamX->WriteF32X( color.A() );
			m_pReconstructedAuthorCLODMesh->SetDiffuseColor( uCount, &pDiffColors[ uCount ] );
		}

		IFXVector4* pSpecColors;
		m_pOriginalAuthorCLODMesh->GetSpecularColors( &pSpecColors );
		for( uCount = 0; uCount < pMinMeshDescription->NumSpecularColors; uCount++ )
		{
			color = pSpecColors[ uCount ];
			pBitStreamX->WriteF32X( color.B() );
			pBitStreamX->WriteF32X( color.G() );
			pBitStreamX->WriteF32X( color.R() );
			pBitStreamX->WriteF32X( color.A() );
			m_pReconstructedAuthorCLODMesh->SetSpecularColor( uCount, &pSpecColors[ uCount ] );
		}

		IFXVector4* pTexCoords;
		m_pOriginalAuthorCLODMesh->GetTexCoords( &pTexCoords );
		for( uCount = 0; uCount < pMinMeshDescription->NumTexCoords; uCount++ )
		{
			pBitStreamX->WriteF32X( pTexCoords[ uCount ].U() );
			pBitStreamX->WriteF32X( pTexCoords[ uCount ].V() );
			pBitStreamX->WriteF32X( pTexCoords[ uCount ].W() );
			pBitStreamX->WriteF32X( pTexCoords[ uCount ].T() );
			m_pReconstructedAuthorCLODMesh->SetTexCoord( uCount, &pTexCoords[ uCount ] );
		}

		U32 uMat;
		IFXAuthorFace facePos;
		IFXAuthorFace faceNorm;
		IFXAuthorFace faceDiff;
		IFXAuthorFace faceSpec;
		IFXAuthorFace faceTexCoord;

		IFXAuthorMaterial *pMeshMat;
		m_pOriginalAuthorCLODMesh->GetMaterials( &pMeshMat );

		for( uCount = 0; uCount < pMinMeshDescription->NumFaces; uCount++ )
		{
			U32 j = 0;

			m_pOriginalAuthorCLODMesh->GetFaceMaterial( uCount, &uMat );
			m_pReconstructedAuthorCLODMesh->SetFaceMaterial( uCount, uMat );
			pBitStreamX->WriteCompressedU32X( uACContextBaseShadingID, uMat );

			m_pOriginalAuthorCLODMesh->GetPositionFace( uCount, &facePos );
			m_pReconstructedAuthorCLODMesh->SetPositionFace( uCount, &facePos );
			pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumPositions,  facePos.VertexA() );

			if(!bExcludeNormals)
			{
				m_pOriginalAuthorCLODMesh->GetNormalFace( uCount, &faceNorm );
				m_pReconstructedAuthorCLODMesh->SetNormalFace( uCount, &faceNorm );
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumNormals, faceNorm.VertexA() );
			}

			if( pMeshMat[ uMat ].m_uDiffuseColors )
			{
				m_pOriginalAuthorCLODMesh->GetDiffuseFace( uCount, &faceDiff );
				m_pReconstructedAuthorCLODMesh->SetDiffuseFace( uCount, &faceDiff );
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumDiffuseColors, faceDiff.VertexA() );
			}

			if( pMeshMat[ uMat ].m_uSpecularColors )
			{
				m_pOriginalAuthorCLODMesh->GetSpecularFace( uCount, &faceSpec );
				m_pReconstructedAuthorCLODMesh->SetSpecularFace( uCount, &faceSpec );
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumSpecularColors, faceSpec.VertexA() );
			}

			for( j = 0; j < pMeshMat[ uMat ].m_uNumTextureLayers; j++ )
			{
				m_pOriginalAuthorCLODMesh->GetTexFace( j, uCount, &faceTexCoord );
				m_pReconstructedAuthorCLODMesh->SetTexFace( j, uCount, &faceTexCoord );
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumTexCoords, faceTexCoord.VertexA() );
			}

			pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumPositions, facePos.VertexB() );
			if(!bExcludeNormals) {
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumNormals, faceNorm.VertexB() );
			}
			if( pMeshMat[ uMat ].m_uDiffuseColors )
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumDiffuseColors, faceDiff.VertexB() );
			if( pMeshMat[ uMat ].m_uSpecularColors )
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumSpecularColors, faceSpec.VertexB() );
			for( j = 0; j < pMeshMat[ uMat ].m_uNumTextureLayers; j++ )
			{
				m_pOriginalAuthorCLODMesh->GetTexFace( j, uCount, &faceTexCoord );
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumTexCoords, faceTexCoord.VertexB() );
			}

			pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumPositions, facePos.VertexC() );
			if(!bExcludeNormals) {
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumNormals, faceNorm.VertexC() );
			}
			if( pMeshMat[ uMat ].m_uDiffuseColors )
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumDiffuseColors, faceDiff.VertexC() );
			if( pMeshMat[ uMat ].m_uSpecularColors )
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumSpecularColors, faceSpec.VertexC() );
			for( j = 0; j < pMeshMat[ uMat ].m_uNumTextureLayers; j++ )
			{
				m_pOriginalAuthorCLODMesh->GetTexFace( j, uCount, &faceTexCoord );
				pBitStreamX->WriteCompressedU32X( uACStaticFull + pMinMeshDescription->NumTexCoords, faceTexCoord.VertexC() );
			}
		}

		IFXCHECKX(m_pOriginalAuthorCLODMesh->Unlock());
		IFXCHECKX(m_pReconstructedAuthorCLODMesh->Unlock());

		pBitStreamX->WriteU32X(0);

		IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
		pBitStreamX->GetDataBlockX(pDataBlockX);
		IFXASSERT(pDataBlockX);

		pDataBlockX->SetBlockTypeX( BlockType_GeneratorCLODBaseMeshContinuationU3D );

		pDataBlockX->SetPriorityX(m_uPriorityCurrent);
		m_uPriorityCurrent += m_uPriorityIncrement;

		rDataBlockQueue.AppendBlockX(*pDataBlockX);
	}
}
