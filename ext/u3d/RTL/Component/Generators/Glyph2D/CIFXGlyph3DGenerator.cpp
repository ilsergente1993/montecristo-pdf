//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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
//  CIFXGlyph3DGenerator.cpp
//
//  DESCRIPTION
//    Implementation file for the text generator classes.
//
//***************************************************************************

#include "IFXCoreCIDs.h"
#include "CIFXGlyph3DGenerator.h"
#include "IFXCheckX.h"
#include "IFXMarkerX.h"
#include <float.h>

U32 CIFXGlyph3DGenerator::AddRef(void)
{
	return ++m_uRefCount;
}

U32 CIFXGlyph3DGenerator::Release(void)
{
	if( 1 == m_uRefCount )
	{

		delete this;
		return 0;
	}

	return --m_uRefCount;
}

IFXRESULT CIFXGlyph3DGenerator::QueryInterface( IFXREFIID interfaceId, void** ppInterface ){
	IFXRESULT iResult = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXGlyph3DGenerator ||
			interfaceId == IID_IFXUnknown )
		{
			*ppInterface = ( IFXGlyph3DGenerator* ) this;
		}
		else if ( interfaceId == IID_IFXMarker )
		{
			*ppInterface = ( IFXMarker* ) this;
		}
		else if ( interfaceId == IID_IFXMarkerX )
		{
			*ppInterface = ( IFXMarkerX* ) this;
		}
		else
		{
			*ppInterface = NULL;

			iResult = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( iResult ) )
			( ( IFXUnknown* ) *ppInterface )->AddRef();
	}
	else
		iResult = IFX_E_INVALID_POINTER;

	IFXRETURN(iResult);

}

IFXRESULT IFXAPI_CALLTYPE CIFXGlyph3DGenerator_Factory( IFXREFIID interfaceId,
									   void**   ppInterface )
{
	IFXRESULT iResult;

	if ( ppInterface )
	{

		CIFXGlyph3DGenerator  *pComponent = new CIFXGlyph3DGenerator;

		if ( pComponent )
		{

			pComponent->AddRef();

			iResult = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}
		else
			iResult = IFX_E_OUT_OF_MEMORY;
	}
	else
		iResult = IFX_E_INVALID_POINTER;

	IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::Initialize(SIFXGlyphGeneratorParams* pParams) {
	IFXRESULT iResult=IFX_OK;

	if(m_pGlyphString!=NULL || m_pContourGenerator!=NULL) {

		iResult=IFX_E_ALREADY_INITIALIZED;
	}

	if(IFXSUCCESS(iResult)) {
		m_pGlyphGenParams=new SIFXGlyphGeneratorParams;
		*m_pGlyphGenParams=*pParams;

	}
	IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::BuildMesh(SIFXGlyphMeshParams* pInitInfo) {
	IFXRESULT iResult=IFX_OK;

	if(m_pGlyphString==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(IFXSUCCESS(iResult)) {
		U32 uFinalMeshGroupIndex=0;
		IFXMeshGroup* pFinalMeshGroup=NULL;
		IFXMeshGroup* pBuildMeshGroup=NULL;

		IFXRELEASE( pInitInfo->pMeshGroup );

		U32 uMeshCount=0;
		iResult=GetTotalMeshCount(pInitInfo, &uMeshCount);
		if(IFXSUCCESS(iResult))
		{
			IFXCreateComponent(CID_IFXMeshGroup, IID_IFXMeshGroup, (void**)&pBuildMeshGroup);
			if(pBuildMeshGroup==NULL)
				iResult=IFX_E_OUT_OF_MEMORY;

			if(IFXSUCCESS(iResult) && uMeshCount!=0)
			{
				iResult=pBuildMeshGroup->Allocate(uMeshCount);
			}

		}

		if(IFXSUCCESS(iResult) && uMeshCount!=0)
		{

			if(m_pMeshToGlyphIndexMap) {

				delete m_pMeshToGlyphIndexMap;
				m_pMeshToGlyphIndexMap=NULL;
			}

			m_pMeshToGlyphIndexMap=new I32[uMeshCount];
			if(m_pMeshToGlyphIndexMap!=NULL) {
				U32 i;
				for( i=0;i<uMeshCount;i++) {
					m_pMeshToGlyphIndexMap[i]=-1;

				}
			}
			else {
				iResult=IFX_E_OUT_OF_MEMORY;
			}
		}

		U32 uGlyphCount, uGlyphIndex;
		uFinalMeshGroupIndex=0;

		if(IFXSUCCESS(iResult))
			iResult = m_pGlyphString->GetCount( &uGlyphCount );

		if(IFXSUCCESS(iResult))
		{
			for(uGlyphIndex=0;uGlyphIndex<uGlyphCount;uGlyphIndex++)
			{
				iResult = BuildGlyph(uGlyphIndex, pInitInfo, pBuildMeshGroup, &uFinalMeshGroupIndex );
				if(!IFXSUCCESS(iResult))
				{
					IFXRELEASE(pBuildMeshGroup);
					break;
				}
			}
		}

		IFXRELEASE(pInitInfo->pMeshGroup);
		if(IFXSUCCESS(iResult) && pBuildMeshGroup!=NULL)
		{
			iResult = CollapseFinalMeshGroup(pBuildMeshGroup,
				&pFinalMeshGroup,
				uGlyphCount);
			if(IFXSUCCESS(iResult))
			{
				pInitInfo->pMeshGroup=pFinalMeshGroup;
				IFXRELEASE(pBuildMeshGroup);

				iResult = ApplyTextureCoordinates(pFinalMeshGroup);
			}
			else
			{
				IFXRELEASE(pBuildMeshGroup);
				IFXRELEASE(pFinalMeshGroup);
			}
		}
	}

	IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::BuildGlyph
(
 U32 uGlyphIndex,
 SIFXGlyphMeshParams* pInitInfo,
 IFXMeshGroup* pFinalMeshGroup,
 U32* pFinalMeshGroupIndex
 )
{
	IFXRESULT iResult=IFX_OK;

	if(pFinalMeshGroup==NULL || pFinalMeshGroupIndex==NULL)
		iResult = IFX_E_INVALID_POINTER;

	IFXMeshGroup* pMeshGroupFront=NULL;
	IFXMeshGroup* pMeshGroupBack=NULL;
	IFXMeshGroup* pMeshGroupTunnel=NULL;
	IFXMeshGroup* pMeshGroupBox=NULL;

	IFXUnknown* pUnknown=NULL;
	iResult=m_pGlyphString->Get(uGlyphIndex, &pUnknown);
	IFXASSERT(IFXSUCCESS(iResult));

	IFXSimpleList* pGlyph=NULL;
	if(IFXSUCCESS(iResult)) {
		iResult=pUnknown->QueryInterface(IID_IFXSimpleList, (void**)&pGlyph);
		IFXASSERT(IFXSUCCESS(iResult));
		IFXRELEASE(pUnknown);
	}

	if(IFXSUCCESS(iResult))
		if(pGlyph && pInitInfo->bTessellate==IFX_TRUE)
		{

			IFXContourTessellator* pContourTessellator=NULL;
			iResult=IFXCreateComponent(CID_IFXContourTessellator,
				IID_IFXContourTessellator,
				(void**) &pContourTessellator);

			IFXASSERT(IFXSUCCESS(iResult));

			SIFXTessellatorProperties *pTessPropertiesFront=NULL;
			SIFXTessellatorProperties sTessPropertiesFront=pInitInfo->sTessellator;

			SIFXTessellatorProperties *pTessPropertiesBack=NULL;
			SIFXTessellatorProperties sTessPropertiesBack=pInitInfo->sTessellator;

			if(pInitInfo->sCombiner.bFrontCap==IFX_TRUE) {
				sTessPropertiesFront.fDepth=0;
				switch(pInitInfo->sCombiner.eFrontCapFacing) {
	  case IFXGlyphBothFacing:
		  sTessPropertiesFront.eFacing=IFXGlyphBothFacing;
		  break;
	  case IFXGlyphOutFacing:
		  sTessPropertiesFront.eFacing=IFXGlyphOutFacing;
		  break;
	  case IFXGlyphInFacing:
		  sTessPropertiesFront.eFacing=IFXGlyphInFacing;
		  break;
	  default:
		  iResult=IFX_E_UNSUPPORTED;
				}

				pTessPropertiesFront = &sTessPropertiesFront;

			}

			if(pInitInfo->sCombiner.bBackCap==IFX_TRUE)
			{

				sTessPropertiesBack.fDepth=pInitInfo->sExtruder.fExtrusionDepth;

				switch(pInitInfo->sCombiner.eBackCapFacing)
				{
				case IFXGlyphBothFacing:
					sTessPropertiesBack.eFacing=IFXGlyphBothFacing;
					break;
				case IFXGlyphOutFacing:
					sTessPropertiesBack.eFacing=IFXGlyphInFacing;
					break;
				case IFXGlyphInFacing:
					sTessPropertiesBack.eFacing=IFXGlyphOutFacing;
					break;
				default:
					iResult=IFX_E_UNSUPPORTED;
				}

				pTessPropertiesBack = &sTessPropertiesBack;

			}

			if(IFXSUCCESS(iResult))
			{
				iResult=pContourTessellator->Tessellate(pGlyph,pTessPropertiesFront,&pMeshGroupFront,pTessPropertiesBack,&pMeshGroupBack);
			}

			IFXRELEASE(pContourTessellator);
		}

		if(IFXSUCCESS(iResult))
			if(pGlyph && pInitInfo->bExtrude==IFX_TRUE)
			{
				IFXContourExtruder* pContourExtruder=NULL;
				iResult=IFXCreateComponent(CID_IFXContourExtruder,
					IID_IFXContourExtruder,
					(void**) &pContourExtruder);
				IFXASSERT(IFXSUCCESS(iResult));

				SIFXExtruderProperties sExtruderProperties=pInitInfo->sExtruder;

				if(IFXSUCCESS(iResult))
				{
					iResult=pContourExtruder->Extrude(&sExtruderProperties, pGlyph, &pMeshGroupTunnel);
					IFXASSERT(IFXSUCCESS(iResult));
				}

				IFXRELEASE(pContourExtruder);
			}

			if(IFXSUCCESS(iResult))
				if(pInitInfo->bTessellate==IFX_TRUE  &&
					pInitInfo->sCombiner.bFrontCap==IFX_TRUE)
					iResult = CopyMeshGroupToFinalMesh(pMeshGroupFront, pFinalMeshGroup, pFinalMeshGroupIndex, uGlyphIndex );

			if(IFXSUCCESS(iResult))
				if(pInitInfo->bTessellate==IFX_TRUE &&
					pInitInfo->sCombiner.bBackCap==IFX_TRUE)
					iResult = CopyMeshGroupToFinalMesh(pMeshGroupBack, pFinalMeshGroup, pFinalMeshGroupIndex, uGlyphIndex );

			if(IFXSUCCESS(iResult))
				if(pInitInfo->bExtrude==IFX_TRUE)
					iResult = CopyMeshGroupToFinalMesh(pMeshGroupTunnel, pFinalMeshGroup, pFinalMeshGroupIndex, uGlyphIndex );

			if(!IFXSUCCESS(iResult) && iResult != IFX_E_OUT_OF_MEMORY)
			{

				iResult = BuildBoundingBox(pInitInfo, pGlyph, &pMeshGroupBox);
				if(IFXSUCCESS(iResult))
				{
					if (*pFinalMeshGroupIndex < pFinalMeshGroup->GetNumMeshes() )
					{
						iResult = CopyMeshGroupToFinalMesh(pMeshGroupBox, pFinalMeshGroup, pFinalMeshGroupIndex, uGlyphIndex );
						IFXASSERT(IFXSUCCESS(iResult));
					}
					else
					{
						iResult = IFX_E_ABORTED;
					}

				}
			}

			IFXRELEASE(pMeshGroupFront);
			IFXRELEASE(pMeshGroupBack);
			IFXRELEASE(pMeshGroupTunnel);
			IFXRELEASE(pMeshGroupBox);

			IFXRELEASE(pGlyph);

			IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::BuildBoundingBox
(
 SIFXGlyphMeshParams* pInitInfo,
 IFXSimpleList* pGlyphList,
 IFXMeshGroup** ppMeshGroup
 )
{
	IFXRESULT iResult=IFX_OK;

	if(pInitInfo==NULL || pGlyphList==NULL || ppMeshGroup==NULL )
	{
		IFXRETURN(IFX_E_INVALID_POINTER);
	}

	IFXUnknown* pUnknown=NULL;

	SIFXContourPoint vContourPosition;

	SIFXContourPoint vMinPosition;
	vMinPosition.x = DBL_MAX;
	vMinPosition.y = DBL_MAX;

	SIFXContourPoint vMaxPosition;
	vMaxPosition.x = -DBL_MAX;
	vMaxPosition.y = -DBL_MAX;

	U32 uPathIndex;
	U32 uPathCount;
	U32 uVertexIndex;
	U32 uVertexCount;

	IFXContour* pContour=NULL;

	if(IFXSUCCESS(iResult)) {

		pGlyphList->GetCount( &uPathCount );

		for(uPathIndex=0;uPathIndex<uPathCount;uPathIndex++)
		{
			pUnknown=NULL;
			pGlyphList->Get(uPathIndex, &pUnknown);
			iResult=pUnknown->QueryInterface(IID_IFXContour, (void**)&pContour);
			if(IFXSUCCESS(iResult) && pContour)
			{
				pContour->GetCount( &uVertexCount );
				pContour->GetPosition(uVertexCount-1,&vContourPosition);

				if(vMinPosition.x>vContourPosition.x) vMinPosition.x=vContourPosition.x;
				if(vMinPosition.y>vContourPosition.y) vMinPosition.y=vContourPosition.y;
				if(vMaxPosition.x<vContourPosition.x) vMaxPosition.x=vContourPosition.x;
				if(vMaxPosition.y<vContourPosition.y) vMaxPosition.y=vContourPosition.y;

				for(uVertexIndex=0;uVertexIndex<uVertexCount;uVertexIndex+=2)
				{

					pContour->GetPosition(uVertexCount-1-uVertexIndex,&vContourPosition);
					if(vMinPosition.x>vContourPosition.x) vMinPosition.x=vContourPosition.x;
					if(vMinPosition.y>vContourPosition.y) vMinPosition.y=vContourPosition.y;
					if(vMaxPosition.x<vContourPosition.x) vMaxPosition.x=vContourPosition.x;
					if(vMaxPosition.y<vContourPosition.y) vMaxPosition.y=vContourPosition.y;
				}
			}

			IFXRELEASE(pContour);
			IFXRELEASE(pUnknown);

		}

	}

	IFXMesh* pMesh = 0;
	IFXCreateComponent(CID_IFXMesh, IID_IFXMesh, (void**)&pMesh);
	if(pMesh==NULL)
		iResult=IFX_E_OUT_OF_MEMORY;

	IFXVertexAttributes vertexAttributes;

	const U32 constVertexCount = 24;
	const U32 constFaceCount = 12;
	if(IFXSUCCESS(iResult))
		iResult=pMesh->Allocate(vertexAttributes,constVertexCount,constFaceCount);

	F32 fZmin = 0.0;
	F32 fZmax;
	if(pInitInfo->bExtrude)
	{
		fZmax = pInitInfo->sExtruder.fExtrusionDepth;
	}
	else
	{
		fZmax = 0.0;
	}

	IFXVector3 pvCubePosition[constVertexCount];
	IFXVector3 pvCubeNormal[constVertexCount];

	pvCubePosition[0].Set((F32)vMinPosition.x , (F32) vMinPosition.y , fZmin);
	pvCubePosition[15] =
		pvCubePosition[17] =
		pvCubePosition[00];

	pvCubePosition[1].Set((F32)vMinPosition.x , (F32) vMaxPosition.y , fZmin);
	pvCubePosition[14] =
		pvCubePosition[20] =
		pvCubePosition[1];

	pvCubePosition[2].Set((F32)vMaxPosition.x , (F32) vMaxPosition.y , fZmin);
	pvCubePosition[5] =
		pvCubePosition[23] =
		pvCubePosition[2];

	pvCubePosition[3].Set((F32)vMaxPosition.x , (F32) vMinPosition.y , fZmin);
	pvCubePosition[4] =
		pvCubePosition[18] =
		pvCubePosition[3];

	pvCubePosition[8].Set((F32)vMaxPosition.x , (F32) vMinPosition.y , -fZmax);
	pvCubePosition[7] =
		pvCubePosition[19] =
		pvCubePosition[8];

	pvCubePosition[9].Set((F32)vMaxPosition.x , (F32) vMaxPosition.y , -fZmax);
	pvCubePosition[6] =
		pvCubePosition[22] =
		pvCubePosition[9];

	pvCubePosition[10].Set((F32)vMinPosition.x , (F32) vMaxPosition.y , -fZmax);
	pvCubePosition[13] =
		pvCubePosition[21] =
		pvCubePosition[10];

	pvCubePosition[11].Set((F32)vMinPosition.x , (F32) vMinPosition.y , -fZmax);
	pvCubePosition[12] =
		pvCubePosition[16] =
		pvCubePosition[11];

	pvCubeNormal[3].Set(0,0,1);
	pvCubeNormal[0] =
		pvCubeNormal[1] =
		pvCubeNormal[2] =
		pvCubeNormal[3];

	pvCubeNormal[7].Set(1,0,0);
	pvCubeNormal[4] =
		pvCubeNormal[5] =
		pvCubeNormal[6] =
		pvCubeNormal[7];

	pvCubeNormal[11].Set(0,0,-1);
	pvCubeNormal[8] =
		pvCubeNormal[9] =
		pvCubeNormal[10] =
		pvCubeNormal[11];

	pvCubeNormal[15].Set(-1,0,0);
	pvCubeNormal[12] =
		pvCubeNormal[13] =
		pvCubeNormal[14] =
		pvCubeNormal[15];

	pvCubeNormal[19].Set(0,-1,0);
	pvCubeNormal[16] =
		pvCubeNormal[17] =
		pvCubeNormal[18] =
		pvCubeNormal[19];

	pvCubeNormal[23].Set(0,1,0);
	pvCubeNormal[20] =
		pvCubeNormal[21] =
		pvCubeNormal[22] =
		pvCubeNormal[23];

	IFXVector3Iter v3iPosition;
	IFXVector3 *pvPosition;

	IFXVector3Iter v3iNormal;
	IFXVector3 *pvNormal;

	pMesh->GetPositionIter(v3iPosition);
	pMesh->GetNormalIter(v3iNormal);

	U32 i=0;
	for(i=0; i< constVertexCount; i++) {
		pvPosition=v3iPosition.Next();
		*pvPosition=pvCubePosition[i];
		pvNormal=v3iNormal.Next();
		*pvNormal=pvCubeNormal[i];
	}

	IFXFaceIter fiFace;
	IFXFace *pfFace;
	pMesh->GetFaceIter(fiFace);

	U32 j = 0;
	for(i = 0; i<constFaceCount; i+=2)
	{
		pfFace=fiFace.Next();
		pfFace->Set(j,j+2,j+1);

		pfFace=fiFace.Next();
		pfFace->Set(j,j+3,j+2);

		j+=4;
	}

	IFXCreateComponent(CID_IFXMeshGroup, IID_IFXMeshGroup, (void**)ppMeshGroup);
	if(*ppMeshGroup==NULL)
	{
		iResult=IFX_E_OUT_OF_MEMORY;
	}

	if(IFXSUCCESS(iResult))
		if(*ppMeshGroup)
		{
			iResult=(*ppMeshGroup)->Allocate(1);
			if(IFXSUCCESS(iResult))
			{
				(*ppMeshGroup)->SetMesh(0, pMesh);
			}
		}

		IFXRELEASE(pMesh);
		IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::CopyMeshGroupToFinalMesh(IFXMeshGroup* pMeshGroup, IFXMeshGroup* pFinalMeshGroup, U32* pFinalMeshGroupIndex, U32 uGlyphIndex )
{
	IFXRESULT iResult=IFX_OK;

	if(pMeshGroup==NULL || pFinalMeshGroup==NULL || pFinalMeshGroupIndex==NULL)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
	{

		U32 uMeshIndex=0;
		U32 uMeshCount=0;
		IFXMesh* pMesh=NULL;
		uMeshCount=pMeshGroup->GetNumMeshes();

		for(uMeshIndex=0; uMeshIndex<uMeshCount; uMeshIndex++)
		{
			pMeshGroup->GetMesh(uMeshIndex, pMesh);
			if(pMesh!=NULL)
			{
				pFinalMeshGroup->SetMesh(*pFinalMeshGroupIndex, pMesh);

				if(m_pMeshToGlyphIndexMap) {
					m_pMeshToGlyphIndexMap[*pFinalMeshGroupIndex]=uGlyphIndex;
				}
			}
			(*pFinalMeshGroupIndex)=(*pFinalMeshGroupIndex)+1;
			IFXRELEASE(pMesh);
		}
	}

	IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::StartGlyphString() {
	IFXRESULT iResult=IFX_OK;

	if(IFXSUCCESS(iResult)) {

		IFXRELEASE(m_pGlyphString);
		IFXRELEASE(m_pGlyphCommands);

		if(IFXSUCCESS(iResult)) {
			iResult=IFXCreateComponent(CID_IFXSimpleList, IID_IFXSimpleList,
				(void**) &m_pGlyphString);
			if(IFXSUCCESS(iResult) && m_pGlyphString) {
				m_pGlyphString->Initialize(1);
				m_dWidthAccumulator=0;
				m_dHeightAccumulator=0;
			}
		}

		if(IFXSUCCESS(iResult)) {
			iResult=IFXCreateComponent(CID_IFXSimpleList, IID_IFXSimpleList,
				(void**) &m_pGlyphCommands);
			if( NULL == m_pGlyphCommands)
				iResult = IFX_E_INVALID_POINTER;
			if(IFXSUCCESS(iResult))
				iResult = m_pGlyphCommands->Initialize(1);
		}

		IFXUnknown* pUnknown=NULL;
		IFXGlyphTagBlock* pTagBlock = NULL;
		U32 uDummy=0;

		if(IFXSUCCESS(iResult))
			iResult=IFXCreateComponent(CID_IFXGlyphTagBlock, IID_IFXGlyphTagBlock,
			(void**) &pTagBlock);
		if(IFXSUCCESS(iResult))
			iResult = pTagBlock->SetType( IFXGlyphTagBlock::IGG_TYPE_STARTGLYPHSTRING );
		if(IFXSUCCESS(iResult))
			iResult = pTagBlock->QueryInterface(IID_IFXUnknown, (void**) &pUnknown);
		if(IFXSUCCESS(iResult))
			iResult = m_pGlyphCommands->Add(pUnknown, &uDummy);

		IFXRELEASE(pUnknown);
		IFXRELEASE(pTagBlock);
	}

	IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::StartGlyph() {
	IFXRESULT iResult=IFX_OK;

	if( NULL == m_pGlyphString )
		iResult = IFX_E_NOT_INITIALIZED;

	if( IFXSUCCESS(iResult))
	{
		U32 uGlyphCount;

		iResult = m_pGlyphString->GetCount( &uGlyphCount );
		if( IFXSUCCESS(iResult))
		{
			if( uGlyphCount > GLYPH_GENERATOR_MAX_CHARS )
			{
				iResult = IFX_E_INVALID_RANGE;
			}
		}
	}

	if( IFXSUCCESS(iResult)) {

		if(m_pContourGenerator)
			EndGlyph(m_pGlyphGenParams->fDefaultGlyphWidth, m_pGlyphGenParams->fDefaultGlyphHeight );

		iResult=IFXCreateComponent(CID_IFXContourGenerator, IID_IFXContourGenerator,
			(void**) &m_pContourGenerator);
		if(IFXSUCCESS(iResult) && m_pContourGenerator)
			iResult=m_pContourGenerator->Initialize();

		if(IFXSUCCESS(iResult)) {
			IFXUnknown* pUnknown=NULL;
			IFXGlyphTagBlock* pTagBlock = NULL;
			U32 uDummy=0;

			if(IFXSUCCESS(iResult))
				iResult=IFXCreateComponent(CID_IFXGlyphTagBlock, IID_IFXGlyphTagBlock,
				(void**) &pTagBlock);
			if(IFXSUCCESS(iResult))
				iResult = pTagBlock->SetType( IFXGlyphTagBlock::IGG_TYPE_STARTGLYPH );
			if(IFXSUCCESS(iResult))
				iResult = pTagBlock->QueryInterface(IID_IFXUnknown, (void**) &pUnknown);
			if(IFXSUCCESS(iResult))
				iResult = m_pGlyphCommands->Add(pUnknown, &uDummy);

			IFXRELEASE(pUnknown);
			IFXRELEASE(pTagBlock);
		}

	}
	IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::EndGlyph(F64 fWidth, F64 fHeight) {
	IFXRESULT iResult=IFX_OK;

	if(m_pGlyphString==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(IFXSUCCESS(iResult)) {

		iResult=EndPath();
		if(IFXSUCCESS(iResult)) {
			m_dWidthAccumulator+=fWidth;
			m_dHeightAccumulator+=fHeight;

			IFXSimpleList* pCompletedGlyph=NULL;
			iResult=IFXCreateComponent(CID_IFXSimpleList, IID_IFXSimpleList,
				(void**) &pCompletedGlyph);
			if(IFXSUCCESS(iResult)) {
				pCompletedGlyph->Initialize(1);
				IFXCHECKX( m_pContourGenerator == NULL );
				iResult=m_pContourGenerator->GetContourList(pCompletedGlyph);
				if(IFXSUCCESS(iResult)) {
					U32 uDummy=0;
					IFXUnknown* pObject=NULL;
					iResult=pCompletedGlyph->QueryInterface(IID_IFXUnknown, (void**)&pObject);
					if(IFXSUCCESS(iResult))
						iResult=m_pGlyphString->Add(pObject, &uDummy);
					IFXRELEASE(pObject);
				}
			}
			IFXRELEASE(pCompletedGlyph);
		}
	}

	if(IFXSUCCESS(iResult)) {
		IFXUnknown* pUnknown=NULL;
		IFXGlyphLineToBlock* pEndBlock = NULL;
		U32 uDummy=0;

		if(IFXSUCCESS(iResult))
			iResult=IFXCreateComponent(CID_IFXGlyphTagBlock, IID_IFXGlyphTagBlock,
			(void**) &pEndBlock);
		if(IFXSUCCESS(iResult))
			iResult = pEndBlock->SetType( IFXGlyph2DCommands::IGG_TYPE_ENDGLYPH );
		if(IFXSUCCESS(iResult))
			iResult = pEndBlock->SetData( fWidth, fHeight );
		if(IFXSUCCESS(iResult))
			iResult = pEndBlock->QueryInterface(IID_IFXUnknown, (void**) &pUnknown);
		if(IFXSUCCESS(iResult))
			iResult = m_pGlyphCommands->Add(pUnknown, &uDummy);

		IFXRELEASE(pUnknown);
		IFXRELEASE(pEndBlock);
	}
	F64 min[2];
	F64 max[2];
	m_pContourGenerator->GetBoundingBox( min, max );
	if( xMin > min[0] )
		xMin = min[0];
	if( xMax < max[0] )
		xMax = max[0];
	if( yMin > min[1] )
		yMin = min[1];
	if( yMax < max[1] )
		yMax = max[1];
	IFXRELEASE(m_pContourGenerator);
	IFXRETURN(iResult);

}

IFXRESULT CIFXGlyph3DGenerator::EndGlyphString() {
	IFXRESULT iResult=IFX_OK;

	if(m_pGlyphString==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(IFXSUCCESS(iResult)) {
		m_dWidthAccumulator=0;
		m_dHeightAccumulator=0;
	}

	if(IFXSUCCESS(iResult)) {
		IFXUnknown* pUnknown=NULL;
		IFXGlyphTagBlock* pTagBlock = NULL;
		U32 uDummy=0;

		if(IFXSUCCESS(iResult))
			iResult=IFXCreateComponent(CID_IFXGlyphTagBlock, IID_IFXGlyphTagBlock,
			(void**) &pTagBlock);
		if(IFXSUCCESS(iResult))
			iResult = pTagBlock->SetType( IFXGlyphTagBlock::IGG_TYPE_ENDGLYPHSTRING );
		if(IFXSUCCESS(iResult))
			iResult = pTagBlock->QueryInterface(IID_IFXUnknown, (void**) &pUnknown);
		if(IFXSUCCESS(iResult))
			iResult = m_pGlyphCommands->Add(pUnknown, &uDummy);

		IFXRELEASE(pUnknown);
		IFXRELEASE(pTagBlock);
	}

	IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::StartPath() {
	IFXRESULT iResult=IFX_OK;
	if(m_pContourGenerator==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(IFXSUCCESS(iResult))
		iResult=m_pContourGenerator->StartPath();

	if(IFXSUCCESS(iResult)) {
		IFXUnknown* pUnknown=NULL;
		IFXGlyphTagBlock* pTagBlock = NULL;
		U32 uDummy=0;

		if(IFXSUCCESS(iResult))
			iResult=IFXCreateComponent(CID_IFXGlyphTagBlock, IID_IFXGlyphTagBlock,
			(void**) &pTagBlock);
		if(IFXSUCCESS(iResult))
			iResult = pTagBlock->SetType( IFXGlyphTagBlock::IGG_TYPE_STARTPATH );
		if(IFXSUCCESS(iResult))
			iResult = pTagBlock->QueryInterface(IID_IFXUnknown, (void**) &pUnknown);
		if(IFXSUCCESS(iResult))
			iResult = m_pGlyphCommands->Add(pUnknown, &uDummy);

		IFXRELEASE(pUnknown);
		IFXRELEASE(pTagBlock);
	}

	IFXRETURN(iResult);

}
IFXRESULT CIFXGlyph3DGenerator::LineTo(F64 fX, F64 fY){
	IFXRESULT iResult=IFX_OK;
	if(m_pContourGenerator==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(IFXSUCCESS(iResult))
		iResult=m_pContourGenerator->LineTo(fX+m_dWidthAccumulator, fY+m_dHeightAccumulator);

	if(IFXSUCCESS(iResult)) {
		IFXUnknown* pUnknown=NULL;
		IFXGlyphLineToBlock* pLineToBlock = NULL;
		U32 uDummy=0;

		if(IFXSUCCESS(iResult))
			iResult=IFXCreateComponent(CID_IFXGlyphLineToBlock, IID_IFXGlyphLineToBlock,
			(void**) &pLineToBlock);
		if(IFXSUCCESS(iResult))
			iResult = pLineToBlock->SetType( IFXGlyphTagBlock::IGG_TYPE_LINETO );
		if(IFXSUCCESS(iResult))
			iResult = pLineToBlock->SetData( fX, fY );
		if(IFXSUCCESS(iResult))
			iResult = pLineToBlock->QueryInterface(IID_IFXUnknown, (void**) &pUnknown);
		if(IFXSUCCESS(iResult))
			iResult = m_pGlyphCommands->Add(pUnknown, &uDummy);

		IFXRELEASE(pUnknown);
		IFXRELEASE(pLineToBlock);
	}

	IFXRETURN(iResult);

}
IFXRESULT CIFXGlyph3DGenerator::MoveTo(F64 fX, F64 fY){
	IFXRESULT iResult=IFX_OK;
	if(m_pContourGenerator==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(IFXSUCCESS(iResult))
		iResult=m_pContourGenerator->MoveTo(fX+m_dWidthAccumulator, fY+m_dHeightAccumulator);

	if(IFXSUCCESS(iResult)) {
		IFXUnknown* pUnknown=NULL;
		IFXGlyphMoveToBlock* pMoveToBlock = NULL;
		U32 uDummy=0;

		if(IFXSUCCESS(iResult))
			iResult=IFXCreateComponent(CID_IFXGlyphMoveToBlock, IID_IFXGlyphMoveToBlock,
			(void**) &pMoveToBlock);
		if(IFXSUCCESS(iResult))
			iResult = pMoveToBlock->SetType( IFXGlyphTagBlock::IGG_TYPE_MOVETO );
		if(IFXSUCCESS(iResult))
			iResult = pMoveToBlock->SetData( fX, fY );
		if(IFXSUCCESS(iResult))
			iResult = pMoveToBlock->QueryInterface(IID_IFXUnknown, (void**) &pUnknown);
		if(IFXSUCCESS(iResult))
			iResult = m_pGlyphCommands->Add(pUnknown, &uDummy);

		IFXRELEASE(pUnknown);
		IFXRELEASE(pMoveToBlock);
	}

	IFXRETURN(iResult);

}
IFXRESULT CIFXGlyph3DGenerator::CurveTo(F64 fCx1, F64 fCy1, F64 fCx2, F64 fCy2, F64 fAx, F64 fAy, U32 uNumberOfCurveSteps){
	IFXRESULT iResult=IFX_OK;
	if(m_pContourGenerator==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(IFXSUCCESS(iResult))
		iResult=m_pContourGenerator->CurveTo(fCx1+m_dWidthAccumulator, fCy1+m_dHeightAccumulator, fCx2+m_dWidthAccumulator, fCy2+m_dHeightAccumulator, fAx+m_dWidthAccumulator, fAy+m_dHeightAccumulator, uNumberOfCurveSteps);

	if(IFXSUCCESS(iResult)) {
		IFXUnknown* pUnknown=NULL;
		IFXGlyphCurveToBlock* pCurveToBlock = NULL;
		U32 uDummy=0;

		if(IFXSUCCESS(iResult))
			iResult=IFXCreateComponent(CID_IFXGlyphCurveToBlock, IID_IFXGlyphCurveToBlock,
			(void**) &pCurveToBlock);
		if(IFXSUCCESS(iResult))
			iResult = pCurveToBlock->SetType( IFXGlyphTagBlock::IGG_TYPE_CURVETO );
		if(IFXSUCCESS(iResult))
			iResult = pCurveToBlock->SetData(fCx1, fCy1, fCx2, fCy2, fAx, fAy, uNumberOfCurveSteps);
		if(IFXSUCCESS(iResult))
			iResult = pCurveToBlock->QueryInterface(IID_IFXUnknown, (void**) &pUnknown);
		if(IFXSUCCESS(iResult))
			iResult = m_pGlyphCommands->Add(pUnknown, &uDummy);

		IFXRELEASE(pUnknown);
		IFXRELEASE(pCurveToBlock);
	}

	IFXRETURN(iResult);

}
IFXRESULT CIFXGlyph3DGenerator::EndPath(){
	IFXRESULT iResult=IFX_OK;
	if(m_pContourGenerator==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(IFXSUCCESS(iResult)) {
		iResult=m_pContourGenerator->EndPath();
	}

	if(IFXSUCCESS(iResult)) {
		IFXUnknown* pUnknown=NULL;
		IFXGlyphTagBlock* pTagBlock = NULL;
		U32 uDummy=0;

		if(IFXSUCCESS(iResult))
			iResult=IFXCreateComponent(CID_IFXGlyphTagBlock, IID_IFXGlyphTagBlock,
			(void**) &pTagBlock);
		if(IFXSUCCESS(iResult))
			iResult = pTagBlock->SetType( IFXGlyphTagBlock::IGG_TYPE_ENDPATH );
		if(IFXSUCCESS(iResult))
			iResult = pTagBlock->QueryInterface(IID_IFXUnknown, (void**) &pUnknown);
		if(IFXSUCCESS(iResult))
			iResult = m_pGlyphCommands->Add(pUnknown, &uDummy);

		IFXRELEASE(pUnknown);
		IFXRELEASE(pTagBlock);
	}

	IFXRETURN(iResult);
}
IFXRESULT CIFXGlyph3DGenerator::GetBoundingBox(F64 pMin[2], F64 pMax[2]){
	IFXRESULT iResult=IFX_OK;

	pMin[0] = xMin;
	pMin[1] = yMin;
	pMax[0] = xMax;
	pMax[1] = yMax;
	IFXRETURN(iResult);
}
IFXRESULT CIFXGlyph3DGenerator::GetCharIndex(U32 uPickedMeshIndex, I32 *pCharIndex)
{

	IFXRESULT iResult=IFX_OK;
	if(m_pContourGenerator==NULL)
		iResult=IFX_E_NOT_INITIALIZED;

	if(m_pMeshToGlyphIndexMap==NULL) {
		iResult=IFX_E_NOT_INITIALIZED;
		*pCharIndex = -1;
	}
	else {
		*pCharIndex = m_pMeshToGlyphIndexMap[uPickedMeshIndex];
	}

	IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::GetGlyphCommandList(IFXSimpleList** ppGlyphList) {
	IFXRESULT iResult = IFX_OK;

	if( NULL == ppGlyphList )
		iResult = IFX_E_INVALID_POINTER;

	if( IFXSUCCESS( iResult ) )
	{
		if( NULL == m_pGlyphCommands )
			iResult = IFX_E_NOT_INITIALIZED;
	}

	if( IFXSUCCESS( iResult) )
	{
		*ppGlyphList = m_pGlyphCommands;
		m_pGlyphCommands->AddRef();
	}

	return iResult;
}

IFXRESULT CIFXGlyph3DGenerator::SetGlyphCommandList(IFXSimpleList* pGlyphList) {
	IFXRESULT iResult = IFX_OK;

	if( NULL == pGlyphList )
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult)) {
		U32 comCnt = 0;
		IFXUnknown* pUnknown = NULL;
		IFXGlyph2DCommands* pCom = NULL;
		IFXGlyphMoveToBlock* pMoveToBlock = NULL;
		IFXGlyphLineToBlock* pLineToBlock = NULL;
		IFXGlyphCurveToBlock* pCurveToBlock = NULL;
		IFXGlyphTagBlock* pTagBlock = NULL;
		IFXGlyph2DCommands::EGLYPH_TYPE comType;

		F64 x1 = 0, x2 = 0, x3 = 0;
		F64 y1 = 0, y2 = 0, y3 = 0;
		U32 numSteps = 1;

		U32 pathDone = 1;
		U32 glyphDone = 1;
		U32 stringDone = 1;
		pGlyphList->GetCount( &comCnt );
		U32 idx;
		for(  idx = 0; idx < comCnt; idx++ )
		{
			pMoveToBlock = NULL;
			pLineToBlock = NULL;
			pCurveToBlock = NULL;
			pTagBlock = NULL;
			pGlyphList->Get( idx, &pUnknown );
			pUnknown->QueryInterface( IID_IFXGlyph2DCommands, (void**)&pCom );
			pCom->GetType( &comType );
			IFXRELEASE( pCom );

			switch( comType )
			{
			case IFXGlyph2DCommands::IGG_TYPE_MOVETO:
				pUnknown->QueryInterface( IID_IFXGlyphMoveToBlock, (void**)&pMoveToBlock );
				pMoveToBlock->GetData( &x1, &y1 );
				MoveTo( x1, y1 );
				IFXRELEASE( pMoveToBlock );
				break;
			case IFXGlyph2DCommands::IGG_TYPE_LINETO:
				pUnknown->QueryInterface( IID_IFXGlyphLineToBlock, (void**)&pLineToBlock );
				pLineToBlock->GetData( &x1, &y1 );
				LineTo( x1, y1 );
				IFXRELEASE( pLineToBlock );
				break;
			case IFXGlyph2DCommands::IGG_TYPE_CURVETO:
				pUnknown->QueryInterface( IID_IFXGlyphCurveToBlock, (void**)&pCurveToBlock );
				pCurveToBlock->GetData( &x1, &y1, &x2, &y2, &x3, &y3, &numSteps );
				CurveTo( x1, y1, x2, y2, x3, y3, numSteps );
				IFXRELEASE( pCurveToBlock );
				break;
			case IFXGlyph2DCommands::IGG_TYPE_STARTGLYPHSTRING:
				StartGlyphString();
				stringDone = 0;
				break;
			case IFXGlyph2DCommands::IGG_TYPE_STARTGLYPH:
				StartGlyph();
				glyphDone = 0;
				break;
			case IFXGlyph2DCommands::IGG_TYPE_STARTPATH:
				StartPath();
				pathDone = 0;
				break;
			case IFXGlyph2DCommands::IGG_TYPE_ENDPATH:
				EndPath();
				stringDone = 1;
				break;
			case IFXGlyph2DCommands::IGG_TYPE_ENDGLYPH:
				pUnknown->QueryInterface( IID_IFXGlyphTagBlock, (void**)&pTagBlock );
				pTagBlock->GetData( &x1, &y1 );
				EndGlyph( x1, y1 );
				IFXRELEASE( pTagBlock );
				glyphDone = 1;
				break;
			case IFXGlyph2DCommands::IGG_TYPE_ENDGLYPHSTRING:
				EndGlyphString();
				stringDone = 1;
				break;
			}
			IFXRELEASE( pUnknown );
		}
		if( !pathDone )
			EndPath();
		if( !glyphDone )
			EndGlyph( m_dWidthAccumulator, m_dHeightAccumulator );
		if( !stringDone )
			EndGlyphString();
	}

	return iResult;
}

IFXRESULT CIFXGlyph3DGenerator::ReplayGlyphCommandList(U32 uCurveSteps) {
	IFXRESULT iResult = IFX_OK;

	IFXSimpleList*    pGlyphList    = m_pGlyphCommands ;
	IFXUnknown*     pUnk      = NULL ;
	IFXGlyph2DCommands* pGlyphCommand = NULL ;
	U32 i       = 0 ;
	U32 uCommandType  = 0 ;
	F64 fDoubleArray[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0} ;

	U32     uTemp     = 0 ;

	if ( (IFXSUCCESS(iResult)) && (pGlyphList != NULL) )
	{
		U32 uListCount = 0;
		iResult = pGlyphList->GetCount( &uListCount );

		for (i=0; (i < uListCount) && (IFXSUCCESS(iResult)); i++)
		{
			iResult = pGlyphList->Get( i, &pUnk );

			if ( (IFXSUCCESS(iResult)) && (pUnk != NULL) )
			{

				iResult = pUnk->QueryInterface( IID_IFXGlyph2DCommands,
					(void**)&pGlyphCommand );

				if (IFXSUCCESS(iResult))
					iResult = pGlyphCommand->GetType( (IFXGlyph2DCommands::EGLYPH_TYPE*)&uCommandType );

				if (IFXSUCCESS(iResult))
				{
					switch( uCommandType )
					{
					case IFXGlyph2DCommands::IGG_TYPE_STARTGLYPHSTRING:

						IFXRELEASE(m_pGlyphString);

						if(IFXSUCCESS(iResult)) {
							iResult=IFXCreateComponent(CID_IFXSimpleList, IID_IFXSimpleList,
								(void**) &m_pGlyphString);
							if(IFXSUCCESS(iResult) && m_pGlyphString) {
								m_pGlyphString->Initialize(1);
								m_dWidthAccumulator=0;
								m_dHeightAccumulator=0;
							}
						}
						break;

					case IFXGlyph2DCommands::IGG_TYPE_STARTGLYPH:

						if( IFXSUCCESS(iResult))
						{
							U32 uGlyphCount;

							iResult = m_pGlyphString->GetCount( &uGlyphCount );
							if( IFXSUCCESS(iResult))
							{
								if( uGlyphCount > GLYPH_GENERATOR_MAX_CHARS )
								{
									iResult = IFX_E_INVALID_RANGE;
								}
							}
						}

						if(m_pContourGenerator)
						{
							IFXRELEASE(m_pContourGenerator);
						}

						if( IFXSUCCESS(iResult)) {

							iResult=IFXCreateComponent(CID_IFXContourGenerator, IID_IFXContourGenerator,
								(void**) &m_pContourGenerator);
							if(IFXSUCCESS(iResult) && m_pContourGenerator)
								iResult=m_pContourGenerator->Initialize();

						}
						break;

					case IFXGlyph2DCommands::IGG_TYPE_STARTPATH:
						m_pContourGenerator->StartPath();
						break;

					case IFXGlyph2DCommands::IGG_TYPE_ENDPATH:
						iResult=m_pContourGenerator->EndPath();
						break;

					case IFXGlyph2DCommands::IGG_TYPE_ENDGLYPHSTRING:
						if(IFXSUCCESS(iResult)) {
							m_dWidthAccumulator=0;
							m_dHeightAccumulator=0;
						}
						break ;

					case IFXGlyph2DCommands::IGG_TYPE_MOVETO:
						{

							IFXGlyphMoveToBlock* pGlyphMoveTo = NULL ;
							iResult = pGlyphCommand->QueryInterface( IID_IFXGlyphMoveToBlock,
								(void**)&pGlyphMoveTo );
							if (IFXSUCCESS(iResult))
								iResult = pGlyphMoveTo->GetData( &fDoubleArray[0],
								&fDoubleArray[1] );

							IFXRELEASE( pGlyphMoveTo );

							m_pContourGenerator->MoveTo
								(
								fDoubleArray[0]+m_dWidthAccumulator,
								fDoubleArray[1]+m_dHeightAccumulator
								);

						}
						break ;

					case IFXGlyph2DCommands::IGG_TYPE_LINETO:
						{

							IFXGlyphLineToBlock* pGlyphLineTo = NULL ;
							iResult = pGlyphCommand->QueryInterface( IID_IFXGlyphLineToBlock,
								(void**)&pGlyphLineTo );
							if (IFXSUCCESS(iResult))
								iResult = pGlyphLineTo->GetData( &fDoubleArray[0],
								&fDoubleArray[1] );

							IFXRELEASE( pGlyphLineTo );

							if(IFXSUCCESS(iResult))
								iResult=m_pContourGenerator->LineTo(
								fDoubleArray[0]+m_dWidthAccumulator,
								fDoubleArray[1]+m_dHeightAccumulator
								);

						}
						break ;

					case IFXGlyph2DCommands::IGG_TYPE_CURVETO:
						{

							IFXGlyphCurveToBlock* pGlyphCurveTo = NULL ;
							iResult = pGlyphCommand->QueryInterface( IID_IFXGlyphCurveToBlock,
								(void**)&pGlyphCurveTo );
							if (IFXSUCCESS(iResult))
								iResult = pGlyphCurveTo->GetData( &fDoubleArray[0],
								&fDoubleArray[1],
								&fDoubleArray[2],
								&fDoubleArray[3],
								&fDoubleArray[4],
								&fDoubleArray[5],
								&uTemp );
							IFXRELEASE( pGlyphCurveTo );

							if(m_pContourGenerator==NULL)
								iResult=IFX_E_NOT_INITIALIZED;

							if(IFXSUCCESS(iResult))
								iResult=m_pContourGenerator->CurveTo(
								fDoubleArray[0]+m_dWidthAccumulator,
								fDoubleArray[1]+m_dHeightAccumulator,
								fDoubleArray[2]+m_dWidthAccumulator,
								fDoubleArray[3]+m_dHeightAccumulator,
								fDoubleArray[4]+m_dWidthAccumulator,
								fDoubleArray[5]+m_dHeightAccumulator,
								uCurveSteps );

						}
						break ;

					case IFXGlyph2DCommands::IGG_TYPE_ENDGLYPH:
						{

							IFXGlyphTagBlock* pGlyphTag = NULL ;
							iResult = pGlyphCommand->QueryInterface( IID_IFXGlyphTagBlock,
								(void**)&pGlyphTag );
							if (IFXSUCCESS(iResult))
								iResult = pGlyphTag->GetData( &fDoubleArray[0],
								&fDoubleArray[1] );

							IFXRELEASE( pGlyphTag );

							if(m_pGlyphString==NULL)
								iResult=IFX_E_NOT_INITIALIZED;

							if(IFXSUCCESS(iResult)) {

								if(IFXSUCCESS(iResult)) {
									m_dWidthAccumulator+=fDoubleArray[0];

									IFXSimpleList* pCompletedGlyph=NULL;
									iResult=IFXCreateComponent(CID_IFXSimpleList, IID_IFXSimpleList,
										(void**) &pCompletedGlyph);
									if(IFXSUCCESS(iResult) && pCompletedGlyph) {
										pCompletedGlyph->Initialize(1);
										iResult=m_pContourGenerator->GetContourList(pCompletedGlyph);
										if(IFXSUCCESS(iResult)) {
											U32 uDummy=0;
											IFXUnknown* pObject=NULL;
											iResult=pCompletedGlyph->QueryInterface(IID_IFXUnknown, (void**)&pObject);
											if(IFXSUCCESS(iResult))
												iResult=m_pGlyphString->Add(pObject, &uDummy);
											IFXRELEASE(pObject);
										}
									}
									IFXRELEASE(pCompletedGlyph);
								}
							}
							IFXRELEASE(m_pContourGenerator);

						}
						break ;

					default:

						break ;
					}
				}

				IFXRELEASE( pGlyphCommand );
			}

			IFXRELEASE( pUnk );
		}
	}

	return iResult;
}

CIFXGlyph3DGenerator::CIFXGlyph3DGenerator()
{
	m_uRefCount=0;
	m_pGlyphString=NULL;
	m_pGlyphCommands = NULL;
	m_pContourGenerator=NULL;
	m_pGlyphGenParams=NULL;
	m_dWidthAccumulator=0;
	m_dHeightAccumulator=0;
	m_pMeshToGlyphIndexMap=NULL;
	xMin = (F64)((U32)-1);
	xMax = -(F64)((U32)-1);
	yMin = (F64)((U32)-1);
	yMax = -(F64)((U32)-1);
}

CIFXGlyph3DGenerator::~CIFXGlyph3DGenerator() {

	IFXRELEASE(m_pGlyphString);
	IFXRELEASE(m_pGlyphCommands);
	IFXRELEASE(m_pContourGenerator);

	if(m_pGlyphGenParams)
		delete m_pGlyphGenParams;

	if(m_pMeshToGlyphIndexMap)
		delete m_pMeshToGlyphIndexMap;

}

IFXRESULT CIFXGlyph3DGenerator::CallTessellator(SIFXGlyphMeshParams* pInitInfo, IFXContourTessellator* pContourTessellator,
												IFXMeshGroup* pFinalMeshGroup, U32* pFinalMeshGroupIndex)
{
	IFXRESULT iResult=IFX_OK;

	U32 uGlyphCount, uGlyphIndex;
	IFXUnknown* pUnknown=NULL;
	IFXSimpleList* pGlyph=NULL;
	IFXMeshGroup* pMeshGroup=NULL;

	SIFXTessellatorProperties sTessProperties=pInitInfo->sTessellator;

	iResult = m_pGlyphString->GetCount( &uGlyphCount );
	uGlyphIndex=0;

	while(uGlyphIndex<uGlyphCount)
	{
		pUnknown=NULL;

		if( IFXSUCCESS(iResult) )
		{
			iResult=m_pGlyphString->Get(uGlyphIndex, &pUnknown);
		}

		if( IFXSUCCESS(iResult) )
		{
			iResult=pUnknown->QueryInterface(IID_IFXSimpleList, (void**)&pGlyph);
		}

		IFXRELEASE( pUnknown );

		if(IFXSUCCESS(iResult) )
		{
			if(pGlyph)
			{

				iResult=pContourTessellator->Tessellate(&sTessProperties, pGlyph, &pMeshGroup);

				if(iResult == IFX_E_ABORTED) {

					iResult = IFX_OK;
					uGlyphIndex++;
					continue;
				}

				if(IFXSUCCESS(iResult))
				{

					if(pMeshGroup!=NULL)
					{

						U32 uMeshIndex=0;
						U32 uMeshCount=0;
						IFXMesh* pMesh=NULL;
						uMeshCount=pMeshGroup->GetNumMeshes();

						while(uMeshIndex<uMeshCount)
						{
							pMeshGroup->GetMesh(uMeshIndex, pMesh);
							if(pMesh!=NULL)
							{
								pFinalMeshGroup->SetMesh(*pFinalMeshGroupIndex, pMesh);

								if(m_pMeshToGlyphIndexMap) {
									m_pMeshToGlyphIndexMap[*pFinalMeshGroupIndex]=uGlyphIndex;
								}

								(*pFinalMeshGroupIndex)=(*pFinalMeshGroupIndex)+1;
							}
							IFXRELEASE(pMesh);
							uMeshIndex++;
						}
					}
				}
			}

			IFXRELEASE(pGlyph);
		}

		uGlyphIndex++;
	}

	IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::GetTotalMeshCount(SIFXGlyphMeshParams* pParams, U32* pCount) {
	IFXRESULT iResult=IFX_OK;

	if(pParams==NULL || pCount==NULL)
		iResult=IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult)) {
		U32 uTotalContourCount=0;
		U32 uTotalMeshCount=0;

		U32 uGlyphCount=0;
		U32 uGlyphIndex=0;
		U32 uCount=0;
		IFXUnknown* pUnknown=NULL;
		IFXSimpleList* pGlyph=NULL;
		iResult = m_pGlyphString->GetCount( &uGlyphCount );

		while(uGlyphIndex<uGlyphCount) {
			pUnknown=NULL;
			pGlyph=NULL;
			iResult=m_pGlyphString->Get(uGlyphIndex, &pUnknown);
			iResult=pUnknown->QueryInterface(IID_IFXSimpleList, (void**)&pGlyph);
			if(IFXSUCCESS(iResult) && pGlyph) {
				uCount=0;
				pGlyph->GetCount( &uCount );
				uTotalContourCount+=uCount;
			}
			IFXRELEASE(pGlyph);
			uGlyphIndex++;
			IFXRELEASE(pUnknown);
		}

		if(IFXSUCCESS(iResult)) {
			if(pParams->bExtrude==IFX_TRUE) {

				if(pParams->sExtruder.eFacing==IFXGlyphBothFacing)
					uTotalMeshCount+=2*uTotalContourCount*(pParams->sExtruder.uDepthSteps);
				else
					uTotalMeshCount+=uTotalContourCount*(pParams->sExtruder.uDepthSteps);

			}

			if(pParams->bTessellate==IFX_TRUE) {

				if(pParams->sCombiner.bFrontCap==IFX_TRUE) {
					if(pParams->sCombiner.eFrontCapFacing==IFXGlyphBothFacing) {
						uTotalMeshCount+=2*uGlyphCount;
					} else
						uTotalMeshCount+=uGlyphCount;
				}
				if(pParams->sCombiner.bBackCap==IFX_TRUE) {
					if(pParams->sCombiner.eBackCapFacing==IFXGlyphBothFacing) {
						uTotalMeshCount+=2*uGlyphCount;
					} else
						uTotalMeshCount+=uGlyphCount;
				}

			}
		}
		*pCount=uTotalMeshCount;
	}
	IFXRETURN(iResult);
}

IFXRESULT CIFXGlyph3DGenerator::ApplyTextureCoordinates(IFXMeshGroup* pMeshGroup)
{
	IFXRESULT iResult = IFX_OK;

	U32 i = 0;

	if(NULL == pMeshGroup)
	{
		iResult = IFX_E_INVALID_POINTER;
	}

	if(IFXSUCCESS(iResult))
	{
		IFXVector3 vMin, vMax;
		U32 uNumMeshes = pMeshGroup->GetNumMeshes();
		IFXMesh* pMesh = 0;
		pMeshGroup->GetMesh(0, pMesh);

		if(pMesh)
		{
			IFXVector3Iter posIter;
			pMesh->GetPositionIter(posIter);
			IFXVector3* pvPos = posIter.Index(0);
			vMin = *pvPos;
			vMax = *pvPos;

			IFXRELEASE(pMesh);

			for(i = 0; i < uNumMeshes && IFXSUCCESS(iResult); i++)
			{
				pMeshGroup->GetMesh(i, pMesh);
				iResult = CalcBoundingBox(pMesh, vMin, vMax);
				IFXRELEASE(pMesh);
			}

			if(IFXSUCCESS(iResult))
			{
				for(i = 0; i < uNumMeshes && IFXSUCCESS(iResult); i++)
				{
					pMeshGroup->GetMesh(i, pMesh);
					iResult = ApplyTextureCoordinates(pMesh, vMin, vMax);
					IFXRELEASE(pMesh);
				}
			}
		}
	}

	return iResult;
}

IFXRESULT CIFXGlyph3DGenerator::ApplyTextureCoordinates(IFXMesh* pMesh,
														IFXVector3 vBoxMin,
														IFXVector3 vBoxMax)
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pMesh)
		iResult = IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult))
	{
		IFXVertexAttributes attribs;
		attribs = pMesh->GetAttributes();

		IFXASSERT(1 == attribs.m_uData.m_uNumTexCoordLayers);

		IFXVector2Iter texCoordIter;
		IFXVector3Iter posIter;
		IFXVector2* pvTexCoord;
		IFXVector3* pvPos;

		pMesh->GetTexCoordIter(texCoordIter);
		pMesh->GetPositionIter(posIter);

		U32 uNumVerts = pMesh->GetMaxNumVertices();

		IFXVector3 boxSize;
		boxSize.Subtract(vBoxMax,vBoxMin);

		F32 eps = 1.0f/1024.0f;

		if(boxSize.X())
			boxSize.X() = (1.0f - 2*eps) / boxSize.X();
		if(boxSize.Y())
			boxSize.Y() = (1.0f - 2*eps) / boxSize.Y();

		U32 i;
		for( i = 0; i < uNumVerts; i++)
		{
			pvPos = posIter.Next();
			pvTexCoord = texCoordIter.Next();

			F32 u,v;

			u = (pvPos->X() - vBoxMin.X()) * boxSize.X() + eps;
			v = (pvPos->Y() - vBoxMin.Y()) * boxSize.Y() + eps;

			pvTexCoord->U() = u;
			pvTexCoord->V() = v;
		}
	}

	return iResult;
}

IFXRESULT CIFXGlyph3DGenerator::CalcBoundingBox(IFXMesh* pMesh,
												IFXVector3& vBoxMin,
												IFXVector3& vBoxMax )
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pMesh)
	{
		iResult = IFX_E_INVALID_POINTER;
	}

	if(IFXSUCCESS(iResult))
	{
		IFXVector3* pvPos;
		IFXVector3Iter posIter;
		pMesh->GetPositionIter(posIter);

		U32 uNumVerts = pMesh->GetMaxNumVertices();
		U32 i;
		for( i = 0; i < uNumVerts; i++)
		{
			pvPos = posIter.Next();

			if(pvPos->X() < vBoxMin.X())
				vBoxMin.X() = pvPos->X();
			if(pvPos->Y() < vBoxMin.Y())
				vBoxMin.Y() = pvPos->Y();

			if(pvPos->X() > vBoxMax.X())
				vBoxMax.X() = pvPos->X();
			if(pvPos->Y() > vBoxMax.Y())
				vBoxMax.Y() = pvPos->Y();
		}
	}

	return iResult;
}

IFXRESULT CIFXGlyph3DGenerator::CollapseFinalMeshGroup(IFXMeshGroup* pInMeshGroup,
													   IFXMeshGroup** ppOutMeshGroup,
													   U32 uGlyphCount )
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == pInMeshGroup)
		iResult = IFX_E_INVALID_POINTER;
	if(NULL == ppOutMeshGroup)
		iResult = IFX_E_INVALID_POINTER;

	IFXMeshGroup* pMeshGroup = NULL;
	U32* pMeshCounts = NULL;
	IFXMesh** ppMeshList = NULL;
	U32 uMeshCount = 0;

	U32 i = 0;
	U32 j = 0;

	if(IFXSUCCESS(iResult))
	{
		IFXCreateComponent(CID_IFXMeshGroup, IID_IFXMeshGroup, (void**)ppOutMeshGroup);
		if(NULL == *ppOutMeshGroup)
			iResult = IFX_E_OUT_OF_MEMORY;
		else
			pMeshGroup = *ppOutMeshGroup;
	}

	if(IFXSUCCESS(iResult))
	{
		iResult = pMeshGroup->Allocate(uGlyphCount);
	}

	if(IFXSUCCESS(iResult))
	{
		pMeshCounts = new U32[uGlyphCount];
		if(NULL == pMeshCounts)
			iResult = IFX_E_OUT_OF_MEMORY;
	}

	if(IFXSUCCESS(iResult))
	{
		uMeshCount = pInMeshGroup->GetNumMeshes();

		for(i = 0; i < uGlyphCount; i++)
		{
			pMeshCounts[i] = 0;
		}

		for(i = 0; i < uMeshCount; i++)
		{

			if(m_pMeshToGlyphIndexMap[i]>=0 && m_pMeshToGlyphIndexMap[i]<(I32)uGlyphCount)
			{
				pMeshCounts[m_pMeshToGlyphIndexMap[i]]++;
			}
		}

		U32 uCurrentIndex = 0;
		for(i =0; i < uGlyphCount && IFXSUCCESS(iResult); i++)
		{
			ppMeshList = new IFXMesh*[pMeshCounts[i]];
			for(j = 0; j < pMeshCounts[i]; j++)
			{
				pInMeshGroup->GetMesh(uCurrentIndex, ppMeshList[j]);
				uCurrentIndex++;
			}
			IFXMesh* pOutMesh = NULL;

			if( pMeshCounts[i] )
				iResult = CollapseGlyph(ppMeshList, &pOutMesh, pMeshCounts[i]);

			if(IFXSUCCESS(iResult))
			{
				pMeshGroup->SetMesh(i, pOutMesh);
			}

			for(j = 0; j < pMeshCounts[i]; j++)
			{
				IFXRELEASE(ppMeshList[j]);
			}

			IFXRELEASE(pOutMesh);

			IFXDELETE_ARRAY(ppMeshList);
		}

		IFXDELETE_ARRAY( pMeshCounts );
	}

	return iResult;
}

IFXRESULT CIFXGlyph3DGenerator::CollapseGlyph(IFXMesh** ppMeshList,
											  IFXMesh** ppOutMesh,
											  U32 uMeshCount )
{
	IFXRESULT iResult = IFX_OK;

	if(NULL == ppMeshList)
		iResult = IFX_E_INVALID_POINTER;
	if(NULL == ppOutMesh)
		iResult = IFX_E_INVALID_POINTER;

	U32 i = 0;
	U32 j = 0;

	U32 uNumVertices = 0;
	U32 uNumFaces = 0;

	IFXMesh* pMesh = NULL;
	if(IFXSUCCESS(iResult))
	{
		for(i = 0; i < uMeshCount; i++)
		{
			uNumVertices += ppMeshList[i]->GetMaxNumVertices();
			uNumFaces += ppMeshList[i]->GetMaxNumFaces();
		}
	}

	if(IFXSUCCESS(iResult))
	{
		IFXCreateComponent(CID_IFXMesh, IID_IFXMesh, (void**)&pMesh);
		if(pMesh == NULL)
			iResult = IFX_E_OUT_OF_MEMORY;
		else
			*ppOutMesh = pMesh;
	}

	if(IFXSUCCESS(iResult))
	{

		IFXVertexAttributes vertexAttributes;

		iResult = pMesh->Allocate(vertexAttributes,uNumVertices,uNumFaces);
	}

	if(IFXSUCCESS(iResult))
	{
		IFXVertexIter dstVertIter;
		IFXVertexIter srcVertIter;
		IFXFaceIter dstFaceIter;
		IFXFaceIter srcFaceIter;

		pMesh->GetVertexIter(dstVertIter);
		pMesh->GetFaceIter(dstFaceIter);

		IFXMesh* pSrcMesh;

		U32 uVerts;
		U32 uFaces;

		U32 uVertexCount = 0;

		for(i = 0; i < uMeshCount; i++)
		{
			pSrcMesh = ppMeshList[i];

			pSrcMesh->GetVertexIter(srcVertIter);
			pSrcMesh->GetFaceIter(srcFaceIter);

			uVerts = pSrcMesh->GetMaxNumVertices();
			uFaces = pSrcMesh->GetMaxNumFaces();

			for(j = 0; j < uVerts; j++)
			{
				*(dstVertIter.GetPosition()) = *(srcVertIter.GetPosition());
				*(dstVertIter.GetNormal()) = *(srcVertIter.GetNormal());
				*(dstVertIter.GetTexCoord()) = *(srcVertIter.GetTexCoord());

				dstVertIter.Next();
				srcVertIter.Next();
			}

			IFXFace* pFace = NULL;
			for(j = 0; j < uFaces; j++)
			{
				pFace = dstFaceIter.Next();
				*pFace = *(srcFaceIter.Next());

				pFace->SetA(pFace->VertexA() + uVertexCount);
				pFace->SetB(pFace->VertexB() + uVertexCount);
				pFace->SetC(pFace->VertexC() + uVertexCount);
			}

			uVertexCount += uVerts;
		}

		pMesh->UpdateVersionWord(IFX_MESH_POSITION);
		pMesh->UpdateVersionWord(IFX_MESH_NORMAL);
		pMesh->UpdateVersionWord(IFX_MESH_TC0);
	}

	return iResult;
}
