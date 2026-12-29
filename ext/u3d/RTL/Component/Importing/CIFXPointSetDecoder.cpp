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

#include "IFXCoreCIDs.h"

#ifndef IFX_DECODER_MAX_ELEMENTS
#define IFX_DECODER_MAX_ELEMENTS (1u << 24)
#endif
#include "CIFXPointSetDecoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXAuthor.h"
#include "IFXSkeleton.h"
#include "IFXACContext.h"
#include "IFXModel.h"
#include "IFXBonesManager.h"

const U32 CIFXPointSetDecoder::m_uMaximumUpdatesPerCall = 64;

CIFXPointSetDecoder::CIFXPointSetDecoder() :
	IFXDEFINEMEMBER(m_pBitStreamX),
	IFXDEFINEMEMBER(m_pPointSetResource),
	IFXDEFINEMEMBER(m_pAuthorPointSet)
{
	m_uRefCount = 0;
	m_uLoadId = 0;
	m_bDone = TRUE;
	m_eWIPType = WIP_NONE;

	m_fMinResolution = 1.0f;
	m_fMaxResolution = 1.0f;

	m_fInverseQuantPosition = 1.0f;
	m_fInverseQuantNormal	= 1.0f;
	m_fInverseQuantTexCoord = 1.0f;

	m_uReservedPointSetParameter0	= 0;
	m_uReservedPointSetParameter1	= 0;
	m_uReservedPointSetParameter2	= 0;
	m_uReservedPointSetParameter3	= 0;

	m_pMaxPointSetDesc			= NULL;
	m_pPointSetDesc				= NULL;
	m_uPositionsRead			= (U32)-1;

	m_uStartResolution =0;
	m_uEndResolution   =0;
	m_currentIndex     =0;

	m_unitScale = 1.0f;
}

CIFXPointSetDecoder::~CIFXPointSetDecoder()
{
}

U32 CIFXPointSetDecoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXPointSetDecoder::Release()
{
	if ( 1 == m_uRefCount ) {
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXPointSetDecoder::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {
		if ( interfaceId == IID_IFXDecoderX )
		{
			*ppInterface = ( IFXDecoderX* ) this;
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
			rc = IFX_E_UNSUPPORTED;
		}
	} else {
		rc = IFX_E_INVALID_POINTER;
	}

	return rc;
}

void CIFXPointSetDecoder::InitializeX(const IFXLoadConfig &lc)
{
	if( lc.m_units > 0.0f )
		m_unitScale = lc.m_units;
	IFXModifierBaseDecoder::InitializeX(lc);
}

void CIFXPointSetDecoder::PutNextBlockX( IFXDataBlockX &rDataBlockX )
{
	if(NULL == m_pDataBlockQueueX) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	m_pDataBlockQueueX->AppendBlockX( rDataBlockX );

	if (NULL == m_pObject)
	{
		U32 uBlockType;
		rDataBlockX.GetBlockTypeX(uBlockType);
		CreateObjectX(rDataBlockX, CID_IFXAuthorPointSetResource);

		IFXRELEASE(m_pPointSetResource);
		IFXCHECKX(m_pObject->QueryInterface(IID_IFXAuthorPointSetResource,(void**)&m_pPointSetResource));

#ifdef KEEP_DATA_BLOCKS
		IFXCHECKX(m_pPointSetResource->BuildDataBlockQueue());
#endif
	}

	m_bDone = FALSE;

#ifdef KEEP_DATA_BLOCKS

	IFXDECLARELOCAL(IFXDataBlockQueueX,pGeneratorDataBlockQueueX);
	m_pPointSetResource->GetDataBlockQueueX( pGeneratorDataBlockQueueX );
	if ( pGeneratorDataBlockQueueX )
		pGeneratorDataBlockQueueX->AppendBlockX( rDataBlockX );
#endif
}

void CIFXPointSetDecoder::TransferX(IFXRESULT &rWarningPartialTransfer)
{

	if ((NULL == m_pBitStreamX) && (FALSE == m_bDone) && (m_eWIPType != WIP_PROGRESSIVE_U3D))
    {
		IFXDataBlockX *pDataBlockX = NULL;
		m_pDataBlockQueueX->GetNextBlockX( pDataBlockX, m_bDone );
		IFXASSERT(pDataBlockX);

		IFXCHECKX(IFXCreateComponent(CID_IFXBitStreamX,IID_IFXBitStreamCompressedX,(void**)&m_pBitStreamX));
		IFXDECLARELOCAL(IFXNameMap, pNameMap);
		m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
		U32 uProfile;
		pNameMap->GetProfile(m_uLoadId, uProfile);
		m_pBitStreamX->SetNoCompressionMode((uProfile & IFXPROFILE_NOCOMPRESSION) ? TRUE : FALSE);

		m_pBitStreamX->SetDataBlockX(*pDataBlockX);

		U32 uBlockType = 0;
		pDataBlockX->GetBlockTypeX(uBlockType);

		switch( uBlockType )
		{
		case BlockType_GeneratorPointSetU3D :
			{

				IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
				IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
				pDataBlockX->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
				m_pPointSetResource->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
				pObjectMD->AppendX(pBlockMD);
			}
			m_eWIPType = WIP_DECLARATION_U3D;
			break;
        case BlockType_GeneratorPointSetContinuationU3D :
			m_eWIPType = WIP_PROGRESSIVE_U3D;
			m_uWIPi = 0;
			break;
		default :
			m_eWIPType = WIP_NONE;
			IFXRELEASE(m_pBitStreamX);
			break;
		}

		IFXRELEASE( pDataBlockX );
	}

	EIFXWIPType wip = m_eWIPType;

	switch(m_eWIPType)
    {
	case WIP_DECLARATION_U3D:
		ProcessAuthorPointSetDeclarationBlockX();
		IFXRELEASE(m_pBitStreamX);
		break;
    case WIP_PROGRESSIVE_U3D:
		ProcessAuthorPointSetContinuationBlockX();
		break;
    case WIP_NONE:
		break;
	default:
		break;
	}

	if (wip != WIP_NONE) {
		IFXCHECKX(m_pPointSetResource->SetAuthorPointSet(m_pAuthorPointSet));
	}

	if (wip == WIP_DECLARATION_U3D) {
		IFXDECLARELOCAL(IFXSceneGraph,pSG);
		IFXDECLARELOCAL(IFXPalette,pPalette);
		IFXDECLARELOCAL(IFXPalette,pGP);
		U32 index = 0;
		IFXCHECKX(m_pCoreServices->GetSceneGraph(IID_IFXSceneGraph,(void**)&pSG));
		pSG->GetPalette( IFXSceneGraph::NODE, &pPalette );
		pSG->GetPalette( IFXSceneGraph::GENERATOR, &pGP );
		pGP->Find(m_stringObjectName, &index);
		U32 size = 0;
		pPalette->GetPaletteSize(&size);
		U32 i;
		for ( i = 0; i < size; i++) {
			IFXDECLARELOCAL(IFXModel,pObject);
			pPalette->GetResourcePtr( i, IID_IFXModel, (void**)&pObject );
			if (pObject && (pObject->GetResourceIndex() == index))
				pObject->SetResourceIndex(index);
		}
	}

	if(NULL != m_pBitStreamX || m_bDone == FALSE) {
		rWarningPartialTransfer = IFX_W_PARTIAL_TRANSFER;
	} else {
		rWarningPartialTransfer = IFX_OK;
	}
}

void CIFXPointSetDecoder::ProcessAuthorPointSetDeclarationBlockX()
{

	IFXASSERT(m_pBitStreamX);
#ifdef _DEBUG
	IFXRESULT rc = IFX_OK;
#endif

	IFXString stringName;
	m_pBitStreamX->ReadIFXStringX(stringName);

	U32 uChainIndex;
    m_pBitStreamX->ReadU32X(uChainIndex);

	IFXAuthorPointSetDesc sMaxPointSetDesc;
	IFXAuthorPointSetDesc* pMaxPointSetDesc = &sMaxPointSetDesc;

	if( m_unitScale > 0.0f && m_unitScale != 1.0f )
	{
		IFXMatrix4x4 matrix = m_pPointSetResource->GetTransform();
		IFXVector3 scale( (F32)m_unitScale, (F32)m_unitScale, (F32)m_unitScale );
		matrix.Scale( scale );
		m_pPointSetResource->SetTransform( matrix );
	}

	IFXASSERT(pMaxPointSetDesc);

	m_pBitStreamX->ReadU32X(m_uReservedPointSetParameter0);

	m_pBitStreamX->ReadU32X(pMaxPointSetDesc->m_numPoints);

	m_pBitStreamX->ReadU32X(pMaxPointSetDesc->m_numPositions);

	m_pBitStreamX->ReadU32X(pMaxPointSetDesc->m_numNormals);

	m_pBitStreamX->ReadU32X(pMaxPointSetDesc->m_numDiffuseColors);

	m_pBitStreamX->ReadU32X(pMaxPointSetDesc->m_numSpecularColors);

	m_pBitStreamX->ReadU32X(pMaxPointSetDesc->m_numTexCoords);

	m_pBitStreamX->ReadU32X(pMaxPointSetDesc->m_numMaterials);

	if (pMaxPointSetDesc->m_numPoints > IFX_DECODER_MAX_ELEMENTS ||
		pMaxPointSetDesc->m_numPositions > IFX_DECODER_MAX_ELEMENTS ||
		pMaxPointSetDesc->m_numNormals > IFX_DECODER_MAX_ELEMENTS ||
		pMaxPointSetDesc->m_numDiffuseColors > IFX_DECODER_MAX_ELEMENTS ||
		pMaxPointSetDesc->m_numSpecularColors > IFX_DECODER_MAX_ELEMENTS ||
		pMaxPointSetDesc->m_numTexCoords > IFX_DECODER_MAX_ELEMENTS ||
		pMaxPointSetDesc->m_numMaterials > IFX_DECODER_MAX_ELEMENTS)
		IFXCHECKX(IFX_E_INVALID_FILE);

	{
		IFXAuthorPointSetDesc sZeroPointSetDesc;
		sZeroPointSetDesc.m_numPoints			=0;
		sZeroPointSetDesc.m_numDiffuseColors	=0;
		sZeroPointSetDesc.m_numNormals			=0;
		sZeroPointSetDesc.m_numPositions		=0;
		sZeroPointSetDesc.m_numSpecularColors	=0;
		sZeroPointSetDesc.m_numTexCoords		=0;
		sZeroPointSetDesc.m_numMaterials       =pMaxPointSetDesc->m_numMaterials;

		IFXRELEASE(m_pAuthorPointSet);
		IFXCHECKX(IFXCreateComponent(CID_IFXAuthorPointSet,IID_IFXAuthorPointSet,(void**)&m_pAuthorPointSet));
		IFXASSERT(m_pAuthorPointSet);

		if (pMaxPointSetDesc->m_numNormals && pMaxPointSetDesc->m_numNormals < 2*pMaxPointSetDesc->m_numPoints)
			pMaxPointSetDesc->m_numNormals = 2*pMaxPointSetDesc->m_numPoints;
		if (pMaxPointSetDesc->m_numDiffuseColors && pMaxPointSetDesc->m_numDiffuseColors < 2*pMaxPointSetDesc->m_numPoints)
			pMaxPointSetDesc->m_numDiffuseColors = 2*pMaxPointSetDesc->m_numPoints;
		if (pMaxPointSetDesc->m_numSpecularColors && pMaxPointSetDesc->m_numSpecularColors < 2*pMaxPointSetDesc->m_numPoints)
			pMaxPointSetDesc->m_numSpecularColors = 2*pMaxPointSetDesc->m_numPoints;
		if (pMaxPointSetDesc->m_numTexCoords && pMaxPointSetDesc->m_numTexCoords < 2*pMaxPointSetDesc->m_numPoints)
			pMaxPointSetDesc->m_numTexCoords = 2*pMaxPointSetDesc->m_numPoints;

        IFXCHECKX(m_pAuthorPointSet->Allocate(&sMaxPointSetDesc));

#ifdef _DEBUG
		rc =
#endif
		m_pAuthorPointSet->SetPointSetDesc(&sZeroPointSetDesc);
		IFXASSERT(rc == IFX_OK);
	}

	{
		IFXAuthorMaterial* pMaterial = NULL;
		IFXCHECKX(m_pAuthorPointSet->GetMaterials(&pMaterial));

		U32 i = 0;
		for( i=0; i < pMaxPointSetDesc->m_numMaterials; i++) {

			U32 uMaterialAttributes = 0;
			m_pBitStreamX->ReadU32X(uMaterialAttributes);
			if(uMaterialAttributes & 1) {
				pMaterial[i].m_uDiffuseColors = TRUE;
			} else {
				pMaterial[i].m_uDiffuseColors = FALSE;
			}
			if(uMaterialAttributes & 2) {
				pMaterial[i].m_uSpecularColors = TRUE;
			} else {
				pMaterial[i].m_uSpecularColors = FALSE;
			}

			if(pMaxPointSetDesc->m_numNormals)
				pMaterial[i].m_uNormals = TRUE;
			else
				pMaterial[i].m_uNormals = FALSE;

			m_pBitStreamX->ReadU32X(pMaterial[i].m_uNumTextureLayers );

			IFXASSERT(IFX_MAX_TEXUNITS >= pMaterial[i].m_uNumTextureLayers);

			if (pMaterial[i].m_uNumTextureLayers > IFX_MAX_TEXUNITS)
				IFXCHECKX(IFX_E_INVALID_FILE);

			U32 j = 0;
			for(j = 0; j < pMaterial[i].m_uNumTextureLayers; j++) {
				m_pBitStreamX->ReadU32X(pMaterial[i].m_uTexCoordDimensions[j]);
			}

			m_pBitStreamX->ReadU32X(pMaterial[i].m_uOriginalMaterialID);
		}
	}

	U32 uQualityFactor = 0;

	m_pBitStreamX->ReadU32X(uQualityFactor);

	m_pBitStreamX->ReadU32X(uQualityFactor);

	m_pBitStreamX->ReadU32X(uQualityFactor);

	m_pBitStreamX->ReadF32X(m_fInverseQuantPosition);
	m_pBitStreamX->ReadF32X(m_fInverseQuantNormal);
	m_pBitStreamX->ReadF32X(m_fInverseQuantTexCoord);
	m_pBitStreamX->ReadF32X(m_fInverseQuantDiffuseColor);
	m_pBitStreamX->ReadF32X(m_fInverseQuantSpecularColor);

	m_pBitStreamX->ReadU32X(m_uReservedPointSetParameter1);
	m_pBitStreamX->ReadU32X(m_uReservedPointSetParameter2);
	m_pBitStreamX->ReadU32X(m_uReservedPointSetParameter3);

	U32 uBoneCount;
	IFXBoneInfo *pBoneInfo = NULL;

	m_pBitStreamX->ReadU32X( uBoneCount );

	if ( 0 != uBoneCount)
	{
		IFXSkeleton *pSkeleton = NULL;

		if ( uBoneCount > m_pBitStreamX->GetRemainingBytesX() / 2 )

			IFXCHECKX(IFX_E_INVALID_FILE);

		pBoneInfo = new IFXBoneInfo[uBoneCount];
		if ( NULL == pBoneInfo ) {
			IFXCHECKX(IFX_E_OUT_OF_MEMORY);
		}

		U32 i = 0;
		F32 x,y,z;
		for ( i = 0; i < uBoneCount ; i++ )
		{

			m_pBitStreamX->ReadIFXStringX((pBoneInfo[i].stringBoneName));

			m_pBitStreamX->ReadIFXStringX((pBoneInfo[i].stringParentName));

			U32 uBoneAttributes = 0;
			m_pBitStreamX->ReadU32X(uBoneAttributes);
			pBoneInfo[i].uBoneAttributes = uBoneAttributes;

			m_pBitStreamX->ReadF32X((pBoneInfo[i].fBoneLength));

			m_pBitStreamX->ReadF32X(x);
			m_pBitStreamX->ReadF32X(y);
			m_pBitStreamX->ReadF32X(z);
			pBoneInfo[i].v3BoneDisplacement.Set(x,y,z);

			F32 a,b,c,d;
			m_pBitStreamX->ReadF32X(a);
			m_pBitStreamX->ReadF32X(b);
			m_pBitStreamX->ReadF32X(c);
			m_pBitStreamX->ReadF32X(d);
			pBoneInfo[i].v4BoneRotation.Set(a,b,c,d);

			if(IFXSKELETON_LINKPRESENT & uBoneAttributes)
			{

				m_pBitStreamX->ReadU32X((pBoneInfo[i].uNumLinks));

				m_pBitStreamX->ReadF32X((pBoneInfo[i].fLinkLength));
			}

			if(IFXSKELETON_JOINTPRESENT & uBoneAttributes)
			{

				m_pBitStreamX->ReadF32X(a);
				m_pBitStreamX->ReadF32X(b);
				m_pBitStreamX->ReadF32X(c);
				m_pBitStreamX->ReadF32X(d);

				pBoneInfo[i].v2StartJointCenter.Set(a,b);
				pBoneInfo[i].v2StartJointScale.Set(c,d);

				m_pBitStreamX->ReadF32X(a);
				m_pBitStreamX->ReadF32X(b);
				m_pBitStreamX->ReadF32X(c);
				m_pBitStreamX->ReadF32X(d);

				pBoneInfo[i].v2EndJointCenter.Set(a,b);
				pBoneInfo[i].v2EndJointScale.Set(c,d);
			}

			m_pBitStreamX->ReadF32X((pBoneInfo[i].fRotationConstraintXMax));
			m_pBitStreamX->ReadF32X((pBoneInfo[i].fRotationConstraintXMin));
			m_pBitStreamX->ReadF32X((pBoneInfo[i].fRotationConstraintYMax));
			m_pBitStreamX->ReadF32X((pBoneInfo[i].fRotationConstraintYMin));
			m_pBitStreamX->ReadF32X((pBoneInfo[i].fRotationConstraintZMax));
			m_pBitStreamX->ReadF32X((pBoneInfo[i].fRotationConstraintZMin));
		}

		IFXCHECKX(IFXCreateComponent( CID_IFXSkeleton, IID_IFXSkeleton, (void **)&pSkeleton ));

		U32 j = 0;
		for( i = 0; i < uBoneCount; i++ )
		{
			pBoneInfo[i].iParentBoneID = -1;

			for( j = 0; j < uBoneCount; j++ )
			{
				if( i != j && pBoneInfo[i].stringParentName == pBoneInfo[j].stringBoneName )
				{
					pBoneInfo[i].iParentBoneID = j;
					j = uBoneCount;
				}
			}
		}

		for( i = 0; i < uBoneCount; i++ )
		{
			pSkeleton->SetBoneInfo( i, &pBoneInfo[i] );
		}

		m_pPointSetResource->SetBones( pSkeleton );

        IFXBonesManager *pBonesManager = pSkeleton->GetBonesManagerNR();
        IFXCHECKX(NULL != pBonesManager);

        IFXRESULT result = pBonesManager->UpdateReferencePositions();
        IFXCHECKX(IFX_OK == result);

        IFXRELEASE( pSkeleton );
		delete [] pBoneInfo;
	}

	m_eWIPType = WIP_NONE;
}

void CIFXPointSetDecoder::ProcessAuthorPointSetContinuationBlockX()
{

	IFXASSERT(m_pBitStreamX);
	IFXASSERT(m_pAuthorPointSet);

	if (m_uWIPi == 0) {

		m_pMaxPointSetDesc = m_pAuthorPointSet->GetMaxPointSetDesc();
		m_pPointSetDesc    = m_pAuthorPointSet->GetPointSetDesc();

		IFXString stringName;
		m_pBitStreamX->ReadIFXStringX(stringName);

		U32 uChainIndex;
		m_pBitStreamX->ReadU32X( uChainIndex );

		m_pBitStreamX->ReadU32X(m_uStartResolution);
		m_pBitStreamX->ReadU32X(m_uEndResolution);

	}
	IFXCHECKX( m_uEndResolution <= m_pMaxPointSetDesc->m_numPositions );

	m_uPositionsRead = 0;
    U32 i, i0 = m_uWIPi;
	for(i = m_uWIPi; (i < m_uEndResolution)&&(i<i0+m_uMaximumUpdatesPerCall)&&(m_currentIndex <m_uEndResolution ); i++,m_uWIPi++,m_currentIndex++ )
	{
		ReadPointUpdateX(m_currentIndex);

#ifdef DEBUG_VERBOSE
	DumpAuthorPointSet();
#endif

	}

	if (m_uEndResolution == m_pAuthorPointSet->GetMaxPointSetDesc()->m_numPositions) {
		m_bDone = TRUE;
	}

	if ( (m_uWIPi + m_uStartResolution) == m_uEndResolution) {
		IFXRELEASE(m_pBitStreamX);
		m_eWIPType = WIP_NONE;
	} else if (m_uWIPi == i0) {

		IFXCHECKX(IFX_E_INVALID_FILE);
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXPointSetDecoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface ) {

		CIFXPointSetDecoder *pComponent = new CIFXPointSetDecoder;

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

	IFXRETURN(rc);
}

void CIFXPointSetDecoder::CalculatePredictedNormalAtSplitPos(U32 currPosInd, U32 splitPosInd, IFXVector3& vPredictedNormal)
{
	IFXASSERT(m_pPointSetDesc);

	vPredictedNormal = IFXVector3(0.f, 0.f, 0.f);

	if (m_pPointSetDesc->m_numPoints == 0 || m_pPointSetDesc->m_numPositions == 0 || currPosInd == 0)
		return;

	U32 Point;
	m_pAuthorPointSet->GetNormalPoint(splitPosInd, &Point);
	m_pAuthorPointSet->GetNormal(Point,&vPredictedNormal);
}

void CIFXPointSetDecoder::CalculatePredictedColorAtSplitPos(BOOL bDiffuse, U32 currPosInd, U32 splitPosInd,
											IFXVector4& v4PredictedVertColor)
{
	IFXASSERT(m_pPointSetDesc);

	if (m_pPointSetDesc->m_numPoints == 0 || m_pPointSetDesc->m_numPositions == 0)
		return;

	v4PredictedVertColor = IFXVector4(0.f, 0.f, 0.f, 0.f);
	if (currPosInd == 0) return;

	if ( (m_pPointSetDesc->m_numDiffuseColors ==0 && bDiffuse) ||
		 (m_pPointSetDesc->m_numSpecularColors==0 && (!bDiffuse) )) return;

	U32 Point;
	if (bDiffuse) {
		m_pAuthorPointSet->GetDiffusePoint(splitPosInd, &Point);
	} else {
		m_pAuthorPointSet->GetSpecularPoint(splitPosInd, &Point);
	}

	if (bDiffuse) {
		m_pAuthorPointSet->GetDiffuseColor(Point, &v4PredictedVertColor);
	} else {
		m_pAuthorPointSet->GetSpecularColor(Point, &v4PredictedVertColor);
	}
	v4PredictedVertColor.Normalize3();
}

void CIFXPointSetDecoder::ReconstructColorDifference(BOOL bDiffuseColor, U8& u8Signs,
							U32& udR, U32&udG, U32& udB, U32& udA, IFXVector4& v4VertColorDifference)
{
	F32 fInverseQuantVertColor;
	if (bDiffuseColor)
	{
		fInverseQuantVertColor = m_fInverseQuantDiffuseColor;
	}
	else
	{
		fInverseQuantVertColor = m_fInverseQuantSpecularColor;
	}

	if(u8Signs & 1) {
		v4VertColorDifference.R() = - fInverseQuantVertColor * udR;
	} else {
		v4VertColorDifference.R() = fInverseQuantVertColor * udR;
	}
	if(u8Signs & 2) {
		v4VertColorDifference.G() = - fInverseQuantVertColor * udG;
	} else {
		v4VertColorDifference.G() = fInverseQuantVertColor * udG;
	}
	if(u8Signs & 4) {
		v4VertColorDifference.B() = - fInverseQuantVertColor * udB;
	} else {
		v4VertColorDifference.B() = fInverseQuantVertColor * udB;
	}
	if(u8Signs & 8) {
		v4VertColorDifference.A() = - fInverseQuantVertColor * udA;
	} else {
		v4VertColorDifference.A() = fInverseQuantVertColor * udA;
	}
}

void CIFXPointSetDecoder::ReadPointUpdateX(U32 currPosInd)
{

	U32 splitPosInd = 0;
	U32 i;
	if(currPosInd > 1) {
		m_pBitStreamX->ReadCompressedU32X(uACStaticFull+currPosInd,splitPosInd);
	} else {
		m_pBitStreamX->ReadCompressedU32X(uACStaticFull+1,splitPosInd);
		IFXASSERT(splitPosInd==0);
	}
	if (currPosInd>0) {
		IFXASSERT(splitPosInd<currPosInd);
	}

	U8 u8Signs = 0;
	U32 udX = 0;
	U32 udY = 0;
	U32 udZ = 0;
	m_pBitStreamX->ReadCompressedU8X(uACContextPositionDiffSigns,u8Signs);
	m_pBitStreamX->ReadCompressedU32X(uACContextPositionDiffMagX,udX);
	m_pBitStreamX->ReadCompressedU32X(uACContextPositionDiffMagY,udY);
	m_pBitStreamX->ReadCompressedU32X(uACContextPositionDiffMagZ,udZ);

	IFXVector3 vReconstructedPosition, vPredictedPosition(0.f, 0.f, 0.f);
	if (currPosInd>0) {
		m_pAuthorPointSet->GetPosition(splitPosInd, &vPredictedPosition);
	}

	ReconstructPosition(u8Signs, udX, udY, udZ, vReconstructedPosition);
	vReconstructedPosition.Add(vPredictedPosition);

	m_pPointSetDesc->m_numPositions++;
	IFXCHECKX(m_pAuthorPointSet->SetPosition(currPosInd,&vReconstructedPosition));

	U32 uNumLocalNormals = 0;

	m_pBitStreamX->ReadCompressedU32X(uACContextNumLocalNormals, uNumLocalNormals);

	if (uNumLocalNormals>0) {
		IFXVector3 vPredictedNormal(0.f, 0.f, 0.f), vReconstructedNormal;
		CalculatePredictedNormalAtSplitPos(currPosInd, splitPosInd, vPredictedNormal);
		for (i=0; i< uNumLocalNormals; i++) {
			m_pBitStreamX->ReadCompressedU8X(uACContextNormalDiffSigns,u8Signs);
			m_pBitStreamX->ReadCompressedU32X(uACContextNormalDiffMagX,udX);
			m_pBitStreamX->ReadCompressedU32X(uACContextNormalDiffMagY,udY);
			m_pBitStreamX->ReadCompressedU32X(uACContextNormalDiffMagZ,udZ);
			ReconstructNormal(u8Signs, udX, udY, udZ, vReconstructedNormal);
			vReconstructedNormal.Add(vPredictedNormal);

			IFXCHECKX(m_pAuthorPointSet->SetNormal(m_pPointSetDesc->m_numNormals, &vReconstructedNormal));
			m_pPointSetDesc->m_numNormals++;
			IFXASSERT(m_pPointSetDesc->m_numNormals <= m_pAuthorPointSet->GetMaxPointSetDesc()->m_numNormals);
		}
	}

	U32 uNumLocalPoints = 0;
	m_pBitStreamX->ReadCompressedU32X(uACContextNumNewFaces,uNumLocalPoints);

	if (uNumLocalPoints>0) {

		U32 Point;
		U32	NormLocalIndex, DiffColorLocalIndex, SpecColorLocalIndex;
		U32 TexCoordLocalIndex[IFX_MAX_TEXUNITS];
		U32 uMaterialID, iTex;

		for (i=0; i< uNumLocalPoints; i++) {

			U32	PointInd = m_pPointSetDesc->m_numPoints;

			m_pBitStreamX->ReadCompressedU32X(uACContextPointShadingID,uMaterialID);
			IFXASSERT(uMaterialID<m_pPointSetDesc->m_numMaterials);
			IFXCHECKX(m_pAuthorPointSet->SetPointMaterial(PointInd, uMaterialID));

			IFXAuthorMaterial currMaterial;
			IFXCHECKX(m_pAuthorPointSet->GetMaterial(uMaterialID, &currMaterial));

			m_pBitStreamX->ReadCompressedU32X(uACContextNormalLocalIndex,NormLocalIndex);

			U8 u8DupColorPointIndexFlag = 0;
			IFXVector4 v4PredictedVertColor(0.f, 0.f, 0.f, 0.f), v4VertColorDifference;
			U32 udR, udG, udB, udA;

			if (currMaterial.m_uDiffuseColors) {

				m_pBitStreamX->ReadCompressedU8X(uACContextVertColorDupType,u8DupColorPointIndexFlag);

				if (u8DupColorPointIndexFlag==0) {
					m_pBitStreamX->ReadCompressedU8X(uACContextNormalDiffSigns,u8Signs);
					m_pBitStreamX->ReadCompressedU32X(uACContextVertexColorDiffMagR,udR);
					m_pBitStreamX->ReadCompressedU32X(uACContextVertexColorDiffMagG,udG);
					m_pBitStreamX->ReadCompressedU32X(uACContextVertexColorDiffMagB,udB);
					m_pBitStreamX->ReadCompressedU32X(uACContextVertexColorDiffMagA,udA);

					CalculatePredictedColorAtSplitPos(TRUE, currPosInd, splitPosInd, v4PredictedVertColor);
					ReconstructColorDifference(TRUE, u8Signs, udR, udG, udB, udA, v4VertColorDifference);
					v4PredictedVertColor.Add(v4VertColorDifference);
					IFXCHECKX(m_pAuthorPointSet->SetDiffuseColor(m_pPointSetDesc->m_numDiffuseColors, &v4PredictedVertColor));
					DiffColorLocalIndex = m_pPointSetDesc->m_numDiffuseColors;
					m_pPointSetDesc->m_numDiffuseColors++;

				} else {
					DiffColorLocalIndex = m_pPointSetDesc->m_numDiffuseColors-1;
				}
			}

			if (currMaterial.m_uSpecularColors) {

				m_pBitStreamX->ReadCompressedU8X(uACContextVertColorDupType,u8DupColorPointIndexFlag);

				if (u8DupColorPointIndexFlag==0) {
					m_pBitStreamX->ReadCompressedU8X(uACContextNormalDiffSigns,u8Signs);
					m_pBitStreamX->ReadCompressedU32X(uACContextVertexColorDiffMagR,udR);
					m_pBitStreamX->ReadCompressedU32X(uACContextVertexColorDiffMagG,udG);
					m_pBitStreamX->ReadCompressedU32X(uACContextVertexColorDiffMagB,udB);
					m_pBitStreamX->ReadCompressedU32X(uACContextVertexColorDiffMagA,udA);

					CalculatePredictedColorAtSplitPos(FALSE, currPosInd, splitPosInd, v4PredictedVertColor);
					ReconstructColorDifference(FALSE, u8Signs, udR, udG, udB, udA, v4VertColorDifference);
					v4PredictedVertColor.Add(v4VertColorDifference);
					IFXCHECKX(m_pAuthorPointSet->SetSpecularColor(m_pPointSetDesc->m_numSpecularColors, &v4PredictedVertColor));
					SpecColorLocalIndex = m_pPointSetDesc->m_numSpecularColors;
					m_pPointSetDesc->m_numSpecularColors++;

				} else {
					SpecColorLocalIndex = m_pPointSetDesc->m_numSpecularColors-1;
				}

			}

			if (m_pMaxPointSetDesc->m_numTexCoords) {
				IFXVector4	v4PredictedTexCoord( 0.f, 0.f, 0.f, 0.f);
				IFXVector4	v4VertTexCoordDifference;

				for (iTex = 0; iTex < currMaterial.m_uNumTextureLayers; iTex++ ) {

					m_pBitStreamX->ReadCompressedU8X(uACContextTexCoordDupType, u8DupColorPointIndexFlag);

					if (u8DupColorPointIndexFlag == 0) {
						m_pBitStreamX->ReadCompressedU8X(uACContextTexCoordDiffSigns,u8Signs);
						m_pBitStreamX->ReadCompressedU32X(uACContextTexCoordDiffMagU,udR);
						m_pBitStreamX->ReadCompressedU32X(uACContextTexCoordDiffMagV,udG);
						m_pBitStreamX->ReadCompressedU32X(uACContextTexCoordDiffMagS,udB);
						m_pBitStreamX->ReadCompressedU32X(uACContextTexCoordDiffMagT,udA);

						CalculatePredictedTexCoordAtSplitPos(iTex, currPosInd, splitPosInd, v4PredictedTexCoord);
						ReconstructTexCoord( u8Signs, udR, udG, udB, udA, v4VertTexCoordDifference);
						v4PredictedTexCoord.Add(v4VertTexCoordDifference);
						IFXCHECKX(m_pAuthorPointSet->SetTexCoord(m_pPointSetDesc->m_numTexCoords,
																	&v4PredictedTexCoord));
						TexCoordLocalIndex[iTex] = m_pPointSetDesc->m_numSpecularColors;
						m_pPointSetDesc->m_numTexCoords++;

					} else {
						TexCoordLocalIndex[iTex] = m_pPointSetDesc->m_numTexCoords-1;
					}
				}
			}

			if (currMaterial.m_uNormals) {
				U32 oldNormCount = m_pPointSetDesc->m_numNormals - uNumLocalNormals;

				Point = oldNormCount+NormLocalIndex;
				IFXCHECKX(m_pAuthorPointSet->SetNormalPoint(PointInd, &Point));
			}

			m_pAuthorPointSet->SetPositionPoint( m_pPointSetDesc->m_numPoints, &currPosInd );

			m_pPointSetDesc->m_numPoints++;

			if (currMaterial.m_uDiffuseColors) {
				IFXCHECKX(m_pAuthorPointSet->SetDiffusePoint(PointInd, &DiffColorLocalIndex));
			}

			if (currMaterial.m_uSpecularColors) {
				IFXCHECKX(m_pAuthorPointSet->SetSpecularPoint(PointInd, &SpecColorLocalIndex));
			}

			if (m_pPointSetDesc->m_numTexCoords) {
				for (iTex = 0; iTex < currMaterial.m_uNumTextureLayers; iTex++ ) {
					IFXCHECKX(m_pAuthorPointSet->SetTexPoint(iTex, PointInd, &(TexCoordLocalIndex[iTex]) ));
				}
			}
		}
	}
}

void CIFXPointSetDecoder::GetPointsAtPosition(U32& posInd, IFXArray<U32>& Points)
{
	IFXASSERT(m_pAuthorPointSet);
	if (-1>=(int)posInd) {
		Points.Clear();
		return;
	}
	U32* posPoints;
	m_pAuthorPointSet->GetPositionPoints(&posPoints);
	U32 iPos;
	for ( iPos = 0; iPos<m_pAuthorPointSet->GetPointSetDesc()->m_numPoints; iPos++) {
		if (posInd == posPoints[iPos] ) {
			Points.CreateNewElement() = posPoints[iPos];
			break;
		}
	}
}

void CIFXPointSetDecoder::CalculatePredictedTexCoordAtSplitPos(U32 texInd, U32 currPosInd, U32 splitPosInd,
															  IFXVector4& v4PredictedTexCoord)
{
	IFXASSERT(m_pPointSetDesc);
	v4PredictedTexCoord = IFXVector4(0.f, 0.f, 0.f, 0.f);

	if (m_pPointSetDesc->m_numPoints == 0 ||
		m_pPointSetDesc->m_numPositions == 0) return;

	if (currPosInd == 0) return;

	if ( texInd > m_pPointSetDesc->m_numTexCoords ) return;

#ifdef _BEFORE_OPT_
	IFXArray <U32> Points;
	GetPointsAtPosition(splitPosInd, Points);

	U32 numPoints = Points.GetNumberElements();
	if (numPoints == 0) return;

	U32 iPoint, pointInd, Point;

	for(iPoint = 0; iPoint<numPoints; iPoint++)
	{
		pointInd = Points.GetElement(iPoint);
		IFXVector4 v4Temp;

		m_pAuthorPointSet->GetTexPoint(texInd, pointInd, &Point);
		m_pAuthorPointSet->GetTexCoord(Point, &v4Temp);
		v4PredictedTexCoord.Add(v4Temp);
	}
	v4PredictedTexCoord.Scale((F32)numPoints);
#else
	U32 Point;

	m_pAuthorPointSet->GetTexPoint(texInd, splitPosInd, &Point);
	m_pAuthorPointSet->GetTexCoord(Point, &v4PredictedTexCoord);
#endif
}

void CIFXPointSetDecoder::ReconstructPosition(U8 u8Signs, U32 udX, U32 udY, U32 udZ,
										      IFXVector3& vReconstructedPosition)
{
	if(u8Signs & 1) {
		vReconstructedPosition.X() = - m_fInverseQuantPosition * udX;
	} else {
		vReconstructedPosition.X() = m_fInverseQuantPosition * udX;
	}
	if(u8Signs & 2) {
		vReconstructedPosition.Y() = - m_fInverseQuantPosition * udY;
	} else {
		vReconstructedPosition.Y() = m_fInverseQuantPosition * udY;
	}
	if(u8Signs & 4) {
		vReconstructedPosition.Z() = - m_fInverseQuantPosition * udZ;
	} else {
		vReconstructedPosition.Z() = m_fInverseQuantPosition * udZ;
	}
}

void CIFXPointSetDecoder::ReconstructNormal(U8 u8Signs, U32 udX, U32 udY, U32 udZ,
											IFXVector3& vReconstructedNormal)
{
	if(u8Signs & 1) {
		vReconstructedNormal.X() = - m_fInverseQuantNormal * udX;
	} else {
		vReconstructedNormal.X() = m_fInverseQuantNormal * udX;
	}
	if(u8Signs & 2) {
		vReconstructedNormal.Y() = - m_fInverseQuantNormal * udY;
	} else {
		vReconstructedNormal.Y() = m_fInverseQuantNormal * udY;
	}
	if(u8Signs & 4) {
		vReconstructedNormal.Z() = - m_fInverseQuantNormal * udZ;
	} else {
		vReconstructedNormal.Z() = m_fInverseQuantNormal * udZ;
	}
}

void CIFXPointSetDecoder::ReconstructTexCoord(U8 u8Signs, U32 udR, U32 udG, U32 udB, U32 udA,
		                        IFXVector4& v4VertTexCoord)
{
	if(u8Signs & 1) {
		v4VertTexCoord.R() = - m_fInverseQuantTexCoord * udR;
	} else {
		v4VertTexCoord.R() = m_fInverseQuantTexCoord * udR;
	}
	if(u8Signs & 2) {
		v4VertTexCoord.G() = - m_fInverseQuantTexCoord * udG;
	} else {
		v4VertTexCoord.G() = m_fInverseQuantTexCoord * udG;
	}
	if(u8Signs & 4) {
		v4VertTexCoord.B() = - m_fInverseQuantTexCoord * udB;
	} else {
		v4VertTexCoord.B() = m_fInverseQuantTexCoord * udB;
	}

	if(u8Signs & 4) {
		v4VertTexCoord.A() = - m_fInverseQuantTexCoord * udA;
	} else {
		v4VertTexCoord.A() = m_fInverseQuantTexCoord * udA;
	}
}

#ifdef DEBUG_VERBOSE

void DumpAuthorPointSet()
{
	IFXASSERT(m_pAuthorPointSet);

	IFXAuthorPointSetDesc* pPSDesc = m_pAuthorPointSet->GetPointSetDesc();
	IFXTRACE_GENERIC(L"[Author Point Set Dump] AuthorPointSet at  %x\n", m_pAuthorPointSet);
	IFXTRACE_GENERIC(L"Positions: %i, Points: %i, Normals: %i\n",
		pPSDesc->m_numPositions, pPSDesc->m_numPoints, pPSDesc->m_numNormals);

	IFXTRACE_GENERIC(L" Diffuse colors: %i, Specular Colors: %i, Materials: %i\n",
		pPSDesc->m_numDiffuseColors, pPSDesc->m_numSpecularColors, pPSDesc->m_numMaterials);

	IFXVector3 pnt;
	U32 point;
	U32 j;
  	for (j=0; j<pPSDesc->m_numPoints; j++) {
		IFXTRACE_GENERIC(L" Point index: %i\n", j);
		if (pPSDesc->m_numPositions>0) {
			IFXCHECKX(m_pAuthorPointSet->GetPositionPoint(j, &point));
		}
		IFXTRACE_GENERIC(L"\t Point position:  %i\n",	point);
		if (pPSDesc->m_numNormals>0) {
			IFXCHECKX(m_pAuthorPointSet->GetNormalPoint(j, &point));
			IFXTRACE_GENERIC(L"\t Point normal:   %i \n",	point);

			m_pAuthorPointSet->GetPosition(point, &pnt);
			IFXTRACE_GENERIC(L"\t Normal vector :%f	%f	%f\n", pnt.X(), pnt.Y(), pnt.Z() );

		}
		if (pPSDesc->m_numDiffuseColors>0) {
			IFXCHECKX(m_pAuthorPointSet->GetDiffusePoint(j, &point));
			IFXTRACE_GENERIC(L"\t Line Diffuse colors:   %i  \n",	point);
		}
		if (pPSDesc->m_numSpecularColors>0) {
			IFXCHECKX(m_pAuthorPointSet->GetSpecularPoint(j, &point));
			IFXTRACE_GENERIC(L"\t Line Specular colors:  %i  \n",	point);
		}
		if (pPSDesc->m_numMaterials>0) {
			U32 uMaterial;
			IFXCHECKX(m_pAuthorPointSet->GetPointMaterial(j, &uMaterial));
			IFXTRACE_GENERIC(L"\t Point material:  %i  \n",	uMaterial);
		}
	}

	IFXVector3 vert;
  	for (j=0; j<pPSDesc->m_numPositions; j++) {
		IFXTRACE_GENERIC(L" Position index: %i", j);

		IFXCHECKX(m_pAuthorPointSet->GetPosition(j, &vert));
		IFXTRACE_GENERIC(L"\t   %f  %f  %f\n",	vert.X(), vert.Y(), vert.Z());
	}
  	for (j=0; j<pPSDesc->m_numNormals; j++) {
		IFXTRACE_GENERIC(L" Normal index: %i", j);

		IFXCHECKX(m_pAuthorPointSet->GetNormal(j, &vert));
		IFXTRACE_GENERIC(L"\t   %f  %f  %f\n",	vert.X(), vert.Y(), vert.Z());
	}
}

#endif
