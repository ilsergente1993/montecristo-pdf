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
//  CIFXAuthorCLODDecoder_Static.cpp
//
//  DESCRIPTION
//
//  NOTES
//
//***************************************************************************

#include "CIFXAuthorCLODDecoder.h"
#include "IFXCoreCIDs.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXException.h"
#include "IFXACContext.h"
#include "IFXExportingCIDs.h"

void CIFXAuthorCLODDecoder::ProcessAuthorCLODStaticGeometryBlockX( U32 uBlockType )
{
	IFXASSERT(m_pBitStreamX);

	IFXString stringName;
	m_pBitStreamX->ReadIFXStringX(stringName);

	if( uBlockType == BlockType_GeneratorCLODBaseMeshContinuationU3D )
	{
		U32 uChainIndex;
		m_pBitStreamX->ReadU32X(uChainIndex);
	}

	const IFXAuthorMeshDesc * pMaxMeshDesc = m_pReconstructedAuthorCLODMesh->GetMaxMeshDesc();

	IFXAuthorMeshDesc samdMinMeshDescription;

	m_pBitStreamX->ReadU32X(samdMinMeshDescription.NumFaces);

	m_pBitStreamX->ReadU32X(samdMinMeshDescription.NumPositions);

	m_pBitStreamX->ReadU32X(samdMinMeshDescription.NumNormals);

	m_pBitStreamX->ReadU32X(samdMinMeshDescription.NumDiffuseColors);

	m_pBitStreamX->ReadU32X(samdMinMeshDescription.NumSpecularColors);

	m_pBitStreamX->ReadU32X(samdMinMeshDescription.NumTexCoords);

	samdMinMeshDescription.NumMaterials = pMaxMeshDesc->NumMaterials;

	IFXCHECKX(m_pReconstructedAuthorCLODMesh->SetMeshDesc( &samdMinMeshDescription ));

	BOOL bExcludeNormals = FALSE;
	IFXASSERT(m_pAuthorCLODResource);
	m_pAuthorCLODResource->GetExcludeNormals(bExcludeNormals);

	if( uBlockType == BlockType_GeneratorCLODBaseMeshContinuationU3D )
	{

		IFXCHECKX(m_pReconstructedAuthorCLODMesh->Lock());
		{
			U32 i = 0;

			if( samdMinMeshDescription.NumPositions )
			{
				IFXVector3* pReconstructedPositions = NULL;
				IFXCHECKX(m_pReconstructedAuthorCLODMesh->GetPositions(&pReconstructedPositions));
				for(i = 0; i < samdMinMeshDescription.NumPositions; i++)
				{
					F32 fX = 0;
					F32 fY = 0;
					F32 fZ = 0;
					m_pBitStreamX->ReadF32X(fX);
					m_pBitStreamX->ReadF32X(fY);
					m_pBitStreamX->ReadF32X(fZ);
					pReconstructedPositions[i].X() = fX;
					pReconstructedPositions[i].Y() = fY;
					pReconstructedPositions[i].Z() = fZ;
				}
			}

			if( samdMinMeshDescription.NumNormals )
			{
				IFXVector3* pReconstructedNormals = NULL;
				IFXCHECKX(m_pReconstructedAuthorCLODMesh->GetNormals(&pReconstructedNormals));
				for(i = 0; i < samdMinMeshDescription.NumNormals; i++)
				{
					F32 fX = 0;
					F32 fY = 0;
					F32 fZ = 0;
					m_pBitStreamX->ReadF32X(fX);
					m_pBitStreamX->ReadF32X(fY);
					m_pBitStreamX->ReadF32X(fZ);
					pReconstructedNormals[i].X() = fX;
					pReconstructedNormals[i].Y() = fY;
					pReconstructedNormals[i].Z() = fZ;
				}
			}

			IFXVector4 color;
			IFXVector4* pReconstructedColors = NULL;

			if( samdMinMeshDescription.NumDiffuseColors )
			{
				IFXCHECKX(m_pReconstructedAuthorCLODMesh->GetDiffuseColors(&pReconstructedColors));
				for(i = 0; i < samdMinMeshDescription.NumDiffuseColors; i++)
				{
					F32 R, G, B, A;
					m_pBitStreamX->ReadF32X( R );
					m_pBitStreamX->ReadF32X( G );
					m_pBitStreamX->ReadF32X( B );
					m_pBitStreamX->ReadF32X( A );
					color.Set( B, G, R, A );

					pReconstructedColors[i] = color;
				}
			}

			if( samdMinMeshDescription.NumSpecularColors )
			{
				IFXCHECKX(m_pReconstructedAuthorCLODMesh->GetSpecularColors(&pReconstructedColors));
				for(i = 0; i < samdMinMeshDescription.NumSpecularColors; i++)
				{
					F32 R, G, B, A;
					m_pBitStreamX->ReadF32X( R );
					m_pBitStreamX->ReadF32X( G );
					m_pBitStreamX->ReadF32X( B );
					m_pBitStreamX->ReadF32X( A );
					color.Set( B, G, R, A );

					pReconstructedColors[i] = color;
				}
			}

			if( samdMinMeshDescription.NumTexCoords )
			{
				IFXVector4* pReconstructedTexCoords = NULL;

				IFXCHECKX(m_pReconstructedAuthorCLODMesh->GetTexCoords(&pReconstructedTexCoords));
				for(i = 0; i < samdMinMeshDescription.NumTexCoords; i++)
				{
					F32 fU = 0;
					F32 fV = 0;
					F32 fW = 0;
					F32 fT = 0;
					m_pBitStreamX->ReadF32X(fU);
					m_pBitStreamX->ReadF32X(fV);
					m_pBitStreamX->ReadF32X(fW);
					m_pBitStreamX->ReadF32X(fT);
					pReconstructedTexCoords[i].U() = fU;
					pReconstructedTexCoords[i].V() = fV;
					pReconstructedTexCoords[i].W() = fW;
					pReconstructedTexCoords[i].T() = fT;
				}
			}

			U32 uFaceMaterial = 0;

			IFXAuthorMaterial* pAuthorMeshMaterial = NULL;
			IFXCHECKX(m_pReconstructedAuthorCLODMesh->GetMaterials(&pAuthorMeshMaterial));

			U32 uNumFaceTypes;
			U32 count, j;
			IFXAuthorFace *faces;

			for(i = 0; i < samdMinMeshDescription.NumFaces; i++)
			{

				m_pBitStreamX->ReadCompressedU32X(uACContextBaseShadingID, uFaceMaterial);

				if (uFaceMaterial >= samdMinMeshDescription.NumMaterials)
					IFXCHECKX(IFX_E_INVALID_FILE);
				m_pReconstructedAuthorCLODMesh->SetFaceMaterial(i,uFaceMaterial);

				uNumFaceTypes = 2 + pAuthorMeshMaterial[uFaceMaterial].m_uNumTextureLayers;
				if( pAuthorMeshMaterial[uFaceMaterial].m_uDiffuseColors )
					uNumFaceTypes++;
				if( pAuthorMeshMaterial[uFaceMaterial].m_uSpecularColors )
					uNumFaceTypes++;
				faces = new IFXAuthorFace[ uNumFaceTypes ];

				m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumPositions, faces[0].VertexA());

				if(!bExcludeNormals) {
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumNormals, faces[1].VertexA());
				}
				count = 2;

				if(pAuthorMeshMaterial[uFaceMaterial].m_uDiffuseColors)
				{
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumDiffuseColors, faces[count].VertexA());
					count++;
				}

				if(pAuthorMeshMaterial[uFaceMaterial].m_uSpecularColors)
				{
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumSpecularColors, faces[count].VertexA());
					count++;
				}

				for( j=0; j < pAuthorMeshMaterial[uFaceMaterial].m_uNumTextureLayers; j++)
				{
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumTexCoords, faces[count].VertexA());
					count++;
				}

				m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumPositions, faces[0].VertexB());
				if(!bExcludeNormals) {
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumNormals, faces[1].VertexB());
				}
				count = 2;
				if(pAuthorMeshMaterial[uFaceMaterial].m_uDiffuseColors)
				{
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumDiffuseColors, faces[count].VertexB());
					count++;
				}
				if(pAuthorMeshMaterial[uFaceMaterial].m_uSpecularColors)
				{
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumSpecularColors, faces[count].VertexB());
					count++;
				}
				for( j=0; j < pAuthorMeshMaterial[uFaceMaterial].m_uNumTextureLayers; j++)
				{
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumTexCoords, faces[count].VertexB());
					count++;
				}

				m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumPositions, faces[0].VertexC());
				if(!bExcludeNormals) {
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumNormals, faces[1].VertexC());
				}
				count = 2;
				if(pAuthorMeshMaterial[uFaceMaterial].m_uDiffuseColors)
				{
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumDiffuseColors, faces[count].VertexC());
					count++;
				}
				if(pAuthorMeshMaterial[uFaceMaterial].m_uSpecularColors)
				{
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumSpecularColors, faces[count].VertexC());
					count++;
				}
				for( j=0; j < pAuthorMeshMaterial[uFaceMaterial].m_uNumTextureLayers; j++)
				{
					m_pBitStreamX->ReadCompressedU32X(uACStaticFull + samdMinMeshDescription.NumTexCoords, faces[count].VertexC());
					count++;
				}

				m_pReconstructedAuthorCLODMesh->SetPositionFace( i, &faces[0] );
				if(!bExcludeNormals) {
					m_pReconstructedAuthorCLODMesh->SetNormalFace( i, &faces[1] );
				}
				count = 2;
				if(pAuthorMeshMaterial[uFaceMaterial].m_uDiffuseColors)
				{
					m_pReconstructedAuthorCLODMesh->SetDiffuseFace( i, &faces[count] );
					count++;
				}
				if(pAuthorMeshMaterial[uFaceMaterial].m_uSpecularColors)
				{
					m_pReconstructedAuthorCLODMesh->SetSpecularFace( i,&faces[count] );
					count++;
				}
				for(j=0; j < pAuthorMeshMaterial[uFaceMaterial].m_uNumTextureLayers; j++)
				{
					m_pReconstructedAuthorCLODMesh->SetTexFace( j,i,&faces[count] );
					count++;
				}

				delete [] faces;
			}

		}

		IFXAuthorFace face;
		U32 tmp;
		for( tmp = 0; tmp < samdMinMeshDescription.NumFaces; tmp++ )
		{
			m_pReconstructedAuthorCLODMesh->GetPositionFace(tmp, &face);
			m_pSetAdjacencyX->AddX( face.VertexA(), tmp );
			m_pSetAdjacencyX->AddX( face.VertexB(), tmp );
			m_pSetAdjacencyX->AddX( face.VertexC(), tmp );
		}

		IFXCHECKX(m_pReconstructedAuthorCLODMesh->Unlock());

	}

	IFXRELEASE(m_pBitStreamX);
	m_eWIPType = WIP_NONE;

	return;
}
