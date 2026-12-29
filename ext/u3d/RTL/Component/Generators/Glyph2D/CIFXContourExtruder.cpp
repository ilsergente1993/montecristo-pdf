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
//	CIFXContourExtruder.cpp
//
//	DESCRIPTION
//		Implementation file for the contour extruder class.
//
//	NOTES
//      None.
//
//***************************************************************************

#include "IFXCoreCIDs.h"
#include "CIFXContourExtruder.h"

#include "IFXContour.h"

#ifdef CONTOUREXTRUDER_BUILD_OPENGL_TESTCODE
#include <time.h>
#endif

#define MAX_BEVEL 5

U32 CIFXContourExtruder::AddRef(void) {
	return ++m_uRefCount;
}

U32 CIFXContourExtruder::Release(void) {
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXContourExtruder::QueryInterface( IFXREFIID interfaceId, void** ppInterface ){
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXContourExtruder ||
			 interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXContourExtruder* ) this;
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

IFXRESULT IFXAPI_CALLTYPE CIFXContourExtruder_Factory( IFXREFIID	interfaceId,
									void**		ppInterface )
{
	IFXRESULT	result;

	if ( ppInterface )
	{

		CIFXContourExtruder	*pComponent	= new CIFXContourExtruder;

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

IFXRESULT CIFXContourExtruder::Extrude(SIFXExtruderProperties* pExtruderProperties, IFXSimpleList* pGlyphList, IFXMeshGroup** ppMeshGroup) {
	IFXRESULT iResult=IFX_OK;

	if(pExtruderProperties==NULL || pGlyphList==NULL || ppMeshGroup==NULL)
		iResult=IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult)) {
		U32 uMeshGroupCount=0;
		pGlyphList->GetCount(&uMeshGroupCount);

		if(pExtruderProperties->eFacing==IFXGlyphBothFacing)
			uMeshGroupCount*=2;

		IFXCreateComponent(CID_IFXMeshGroup, IID_IFXMeshGroup, (void**)ppMeshGroup);
		if(*ppMeshGroup)
			iResult=(*ppMeshGroup)->Allocate(uMeshGroupCount);
	}

	if(IFXSUCCESS(iResult)) {
		U32 uPathCount, uPathIndex;
		IFXUnknown* pUnknown=NULL;
		IFXContour* pContour=NULL;
		IFXMesh* pMesh=NULL;

		uPathIndex=0;
		if(pExtruderProperties->eFacing==IFXGlyphOutFacing ||
			pExtruderProperties->eFacing==IFXGlyphBothFacing) {

			pExtruderProperties->bWindClockWise=IFX_TRUE;
			pExtruderProperties->eNormalOrientation=IFXGlyphInverseNormals;

			pGlyphList->GetCount(&uPathCount);
			while(uPathIndex<uPathCount) {
				pUnknown=NULL;
				pGlyphList->Get(uPathIndex, &pUnknown);
				iResult=pUnknown->QueryInterface(IID_IFXContour, (void**)&pContour);
				if(IFXSUCCESS(iResult) && pContour) {
					iResult=Extrude(pExtruderProperties, pContour, &pMesh);
					if(IFXSUCCESS(iResult)) {

						(*ppMeshGroup)->SetMesh(uPathIndex, pMesh);
						IFXRELEASE(pMesh);
					}
				}
				uPathIndex++;
				IFXRELEASE(pContour);
				IFXRELEASE(pUnknown);
				}
		}

		U32 uPathIndex2=0;
		if(pExtruderProperties->eFacing==IFXGlyphInFacing ||
			pExtruderProperties->eFacing==IFXGlyphBothFacing) {

			pExtruderProperties->bWindClockWise=IFX_FALSE;
			pExtruderProperties->eNormalOrientation=IFXGlyphRegularNormals;

			pGlyphList->GetCount(&uPathCount);
			while(uPathIndex2<uPathCount) {
				pUnknown=NULL;
				pGlyphList->Get(uPathIndex2, &pUnknown);
				iResult=pUnknown->QueryInterface(IID_IFXContour, (void**)&pContour);
				if(IFXSUCCESS(iResult) && pContour) {
					iResult=Extrude(pExtruderProperties, pContour, &pMesh);
					if(IFXSUCCESS(iResult)) {

						(*ppMeshGroup)->SetMesh(uPathIndex, pMesh);
						IFXRELEASE(pMesh);
					}
				}
				uPathIndex++;
				uPathIndex2++;
				IFXRELEASE(pContour);
				IFXRELEASE(pUnknown);

			}
		}

	}

	return iResult;
}

IFXRESULT CIFXContourExtruder::Extrude(SIFXExtruderProperties* pExtruderProperties, IFXContour* pContour, IFXMesh** ppMesh) {
	IFXRESULT iResult=IFX_OK;

	if(pExtruderProperties==NULL || pContour==NULL || ppMesh==NULL)
		iResult=IFX_E_INVALID_POINTER;

	IFXMesh* pMesh=NULL;

	U32 uVertexCount=0;
	U32 uFaceCount=0;

	if(IFXSUCCESS(iResult)) {

		if(pExtruderProperties->uDepthSteps==0)  {
			pExtruderProperties->uDepthSteps=1;
			pExtruderProperties->fExtrusionDepth=0.0001f;
		}
		if(pExtruderProperties->fExtrusionDepth==0)
			pExtruderProperties->fExtrusionDepth=0.0001f;

		if(IFXSUCCESS(iResult)) {

			iResult=DetermineVertexCount(pContour, &uVertexCount, &uFaceCount);

			IFXCreateComponent(CID_IFXMesh, IID_IFXMesh, (void**)&pMesh);
			if(pMesh==NULL)
				iResult=IFX_E_OUT_OF_MEMORY;
			if(IFXSUCCESS(iResult)) {
				IFXVertexAttributes vertexAttributes;

				if(pExtruderProperties->bBevel) {
					iResult=pMesh->Allocate(vertexAttributes,
						uVertexCount*2*(2+1  ),
						uFaceCount*(2+ 1 )
						);
				}
				else
				{
					iResult=pMesh->Allocate(vertexAttributes,
						uVertexCount*2*(1  ),
						uFaceCount*(1  )
						);
				}
			}
		}
	}

	if(IFXSUCCESS(iResult)) {

		U32 uVertexIndex;
		U32 uCurrentMeshVertexIndex=0;
		U32 uCurrentFaceCount=0;

		F32 fDepth;

		F32 eps = (F32)1e-6;

		SIFXContourPoint vContourPosition;
		SIFXContourPoint vContourNormal;

		SIFXContourPoint vPrevContourPosition;
		SIFXContourPoint vPrevContourNormal;

		SIFXContourPoint vNextContourPosition;
		SIFXContourPoint vNextContourNormal;

		IFXVector3 vBevel;
		IFXVector3 vZDirection(0,0,1);
		F32 fBevelDepth;
		BOOL bRoundBevel=IFX_FALSE;
		BOOL bBevel=IFX_FALSE;
		BOOL bBevelFront = IFX_FALSE;
		BOOL bBevelBack = IFX_FALSE;

		IFXVector3Iter v3iPosition;
		IFXVector3* pvPosition;

		IFXVector3Iter v3iNormal;
		IFXVector3* pvNormal;
		IFXVector3 vNormal;
		IFXVector3 vPrevNormal;
		IFXVector3 vNextNormal;

		IFXFaceIter fiFace;
		IFXFace*	pfFace;

		pMesh->GetPositionIter(v3iPosition);
		pMesh->GetNormalIter(v3iNormal);
		pMesh->GetFaceIter(fiFace);

		fDepth=pExtruderProperties->fExtrusionDepth;
		bBevel=pExtruderProperties->bBevel;
		if(bBevel) {
			fBevelDepth=pExtruderProperties->fBevelDepth;
			if(IFXGlyphBevelRound==pExtruderProperties->eBevelType)
			{
				bRoundBevel=IFX_TRUE;
			}
			else
			{
				bRoundBevel=IFX_FALSE;
			}

			if(	IFXGlyphBevelFaceFront==pExtruderProperties->eBevelFace ||
				IFXGlyphBevelFaceBoth==pExtruderProperties->eBevelFace)
			{
				bBevelFront=IFX_TRUE;

			}

			if(	IFXGlyphBevelFaceBack==pExtruderProperties->eBevelFace ||
				IFXGlyphBevelFaceBoth==pExtruderProperties->eBevelFace)
			{
				bBevelBack=IFX_TRUE;

			}
		}
		else {

			bBevelFront=IFX_FALSE;
			bBevelBack=IFX_FALSE;
			bRoundBevel=IFX_TRUE;
			fBevelDepth=0;
		}

		if(bBevel)
		for(uVertexIndex=0;uVertexIndex<uVertexCount;uVertexIndex+=2)
		{

			{

				pContour->Get(uVertexIndex, &vContourPosition, &vContourNormal);
				pContour->Get((uVertexCount+uVertexIndex-1)%uVertexCount, &vPrevContourPosition, &vPrevContourNormal);

				vNormal.Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0.0);
				vPrevNormal.Set((F32)vPrevContourNormal.x, (F32)vPrevContourNormal.y, 0.0);

				if(vNormal.IsApproximately(vPrevNormal,eps)) {

					vBevel=vNormal.Scale(fBevelDepth);
				}
				else {

					F32 fTemp;
					IFXVector3 vTemp;
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						vTemp.CrossProduct(vPrevNormal,vNormal);
					}
					else
					{
						vTemp.CrossProduct(vNormal,vPrevNormal);
					}
					fTemp = IFXVector3::DotProduct(vTemp, vZDirection);

					if (  fTemp > 0.0)  {

						F32 fCosHalfAngle = (F32) sqrt( (1.0 + IFXVector3::DotProduct(vNormal,vPrevNormal)) / 2.0 );
						if(fCosHalfAngle < (F32) 1.0/MAX_BEVEL)
						{
							fCosHalfAngle = (F32) 1.0/MAX_BEVEL;
						}
						F32 fMag = (F32) fBevelDepth / fCosHalfAngle;

						IFXVector3 a,b,c;
						a.Subtract(vPrevNormal,vNormal);
						b.CrossProduct(a,IFXVector3(0,0,-1));
						c.Add(vPrevNormal,vNormal);
						vBevel.Add(b,c);

						vBevel.Normalize();
						vBevel.Scale(fMag);
					}
					else {

						vBevel=vNormal.Scale(fBevelDepth);
					}

				}

				pvPosition=v3iPosition.Next();

				if(IFX_TRUE==bBevelBack)
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fDepth+fBevelDepth);
				}
				else
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fDepth);
				}

				if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
				{
					pvPosition->Subtract(vBevel);
				}
				else
				{
					pvPosition->Add(vBevel);
				}

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else if(bBevelBack==IFX_TRUE)
				{
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals) {
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else {
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
					if(bRoundBevel==IFX_FALSE) {

						pvNormal->Subtract(vZDirection);
						pvNormal->Normalize();
					}
				}
				else
				{
						pvNormal->Set(0, 0, -1);
				}
				uCurrentMeshVertexIndex++;

				pvPosition=v3iPosition.Next();
				pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fDepth);

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else if(bBevelBack==IFX_TRUE)
				{
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else
					{
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}

					pvNormal->Subtract(vZDirection);
					pvNormal->Normalize();
				}
				else
				{
						pvNormal->Set(0, 0, -1);
				}
				uCurrentMeshVertexIndex++;
			}

			{

				pContour->Get((uVertexIndex+1)%uVertexCount, &vContourPosition, &vContourNormal);
				pContour->Get((uVertexIndex+1+1)%uVertexCount, &vNextContourPosition, &vNextContourNormal);

				vNormal.Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0.0);
				vNextNormal.Set((F32)vNextContourNormal.x, (F32)vNextContourNormal.y, 0.0);

				if(vNormal.IsApproximately(vNextNormal,eps))
				{

					vBevel=vNormal.Scale(fBevelDepth);
				}
				else
				{
					F32 fTemp;
					IFXVector3 vTemp;
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						vTemp.CrossProduct(vNextNormal,vNormal);
					}
					else
					{
						vTemp.CrossProduct(vNormal,vNextNormal);
					}
					fTemp = IFXVector3::DotProduct(vTemp, vZDirection);
					if (  fTemp < 0.0)  {
						F32 fCosHalfAngle = (F32) sqrt( (1.0 + IFXVector3::DotProduct(vNormal,vNextNormal)) / 2.0 );
						if(fCosHalfAngle < (F32) 1.0/MAX_BEVEL)
						{
							fCosHalfAngle = (F32) 1.0/MAX_BEVEL;
						}
						F32 fMag = (F32) fBevelDepth / fCosHalfAngle;

						IFXVector3 a,b,c;
						a.Subtract(vNormal,vNextNormal);
						b.CrossProduct(a,IFXVector3(0,0,-1));
						c.Add(vNextNormal,vNormal);
						vBevel.Add(b,c);

						vBevel.Normalize();
						vBevel.Scale(fMag);
					}
					else {
						vBevel=vNormal.Scale(fBevelDepth);
					}
				}

				pvPosition=v3iPosition.Next();
				if(bBevelBack==IFX_TRUE)
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fDepth+fBevelDepth);
				}
				else
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fDepth);
				}

				if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
				{
					pvPosition->Subtract(vBevel);
				}
				else
				{
					pvPosition->Add(vBevel);
				}

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else if(bBevelBack==IFX_TRUE)
				{
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else
					{
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
					if(bRoundBevel==IFX_FALSE) {
						pvNormal->Subtract(vZDirection);
						pvNormal->Normalize();
					}
				}
				else
				{
						pvNormal->Set(0, 0, -1);
				}
				uCurrentMeshVertexIndex++;

				pvPosition=v3iPosition.Next();
				pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fDepth);

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else if(bBevelBack==IFX_TRUE)
				{
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else
					{
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
					pvNormal->Subtract(vZDirection);
					pvNormal->Normalize();
				}
				else
				{
						pvNormal->Set(0, 0, -1);
				}
				uCurrentMeshVertexIndex++;
			}

			{
				pfFace=fiFace.Next();
				uCurrentFaceCount++;
				if(pExtruderProperties->bWindClockWise==IFX_TRUE)
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-4, uCurrentMeshVertexIndex-3);
				else
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-3, uCurrentMeshVertexIndex-4);

				pfFace=fiFace.Next();
				uCurrentFaceCount++;
				if(pExtruderProperties->bWindClockWise==IFX_TRUE)
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-3, uCurrentMeshVertexIndex-1);
				else
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-1, uCurrentMeshVertexIndex-3);

			}

		}

		uVertexIndex=0;
		while(uVertexIndex<uVertexCount) {

			{
				pContour->Get(uVertexIndex, &vContourPosition, &vContourNormal);
				pContour->Get((uVertexCount+uVertexIndex-1)%uVertexCount, &vPrevContourPosition, &vPrevContourNormal);

				vNormal.Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0.0);
				vPrevNormal.Set((F32)vPrevContourNormal.x, (F32)vPrevContourNormal.y, 0.0);

				if(bBevel) {
					if(vNormal.IsApproximately(vPrevNormal,eps)) {
						vBevel=vNormal.Scale(fBevelDepth);
					}
					else {
						F32 fTemp;
						IFXVector3 vTemp;
						if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
						{
							vTemp.CrossProduct(vPrevNormal,vNormal);
						}
						else
						{
							vTemp.CrossProduct(vNormal,vPrevNormal);
						}
						fTemp = IFXVector3::DotProduct(vTemp, vZDirection);
						if (  fTemp > 0.0)  {
							F32 fCosHalfAngle = (F32) sqrt( (1.0 + IFXVector3::DotProduct(vNormal,vPrevNormal)) / 2.0 );
							if(fCosHalfAngle < (F32) 1.0/MAX_BEVEL)
							{
								fCosHalfAngle = (F32) 1.0/MAX_BEVEL;
							}
							F32 fMag = (F32) fBevelDepth / fCosHalfAngle;

							IFXVector3 a,b,c;
							a.Subtract(vPrevNormal,vNormal);
							b.CrossProduct(a,IFXVector3(0,0,-1));
							c.Add(vPrevNormal,vNormal);
							vBevel.Add(b,c);

							vBevel.Normalize();
							vBevel.Scale(fMag);
						}
						else {
							vBevel=vNormal.Scale(fBevelDepth);
						}

					}
				}
				else
				{
					vBevel.Set(0.0,0.0,0.0);
				}

				pvPosition=v3iPosition.Next();
				if(IFX_TRUE==bBevelFront)
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fBevelDepth);
				}
				else
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, 0);
				}

				if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
				{
					pvPosition->Subtract(vBevel);
				}
				else
				{
					pvPosition->Add(vBevel);
				}

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else {
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals) {
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else {
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
				}
				uCurrentMeshVertexIndex++;

				pvPosition=v3iPosition.Next();
				if(IFX_TRUE==bBevelBack)
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fDepth+fBevelDepth);
				}
				else
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fDepth);
				}

				if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
				{
					pvPosition->Subtract(vBevel);
				}
				else
				{
					pvPosition->Add(vBevel);
				}

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else {
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals) {
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else {
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
				}
				uCurrentMeshVertexIndex++;

			}

			{
				pContour->Get((uVertexIndex+1)%uVertexCount, &vContourPosition, &vContourNormal);
				pContour->Get((uVertexIndex+1+1)%uVertexCount, &vNextContourPosition, &vNextContourNormal);

				vNormal.Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0.0);
				vNextNormal.Set((F32)vNextContourNormal.x, (F32)vNextContourNormal.y, 0.0);

				if(bBevel) {
					if(vNormal.IsApproximately(vNextNormal,eps))
						vBevel=vNormal.Scale(fBevelDepth);
					else {
						F32 fTemp;
						IFXVector3 vTemp;
						if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
						{
							vTemp.CrossProduct(vNextNormal,vNormal);
						}
						else
						{
							vTemp.CrossProduct(vNormal,vNextNormal);
						}
						fTemp = IFXVector3::DotProduct(vTemp, vZDirection);
						if (  fTemp < 0.0)
						{
							F32 fCosHalfAngle = (F32) sqrt( (1.0 + IFXVector3::DotProduct(vNormal,vNextNormal)) / 2.0 );
							if(fCosHalfAngle < (F32) 1.0/MAX_BEVEL)
							{
								fCosHalfAngle = (F32) 1.0/MAX_BEVEL;
							}
							F32 fMag = (F32) fBevelDepth / fCosHalfAngle;

							IFXVector3 a,b,c;
							a.Subtract(vNormal,vNextNormal);
							b.CrossProduct(a,IFXVector3(0,0,-1));
							c.Add(vNextNormal,vNormal);
							vBevel.Add(b,c);

							vBevel.Normalize();
							vBevel.Scale(fMag);
						}
						else
						{
							vBevel=vNormal.Scale(fBevelDepth);
						}
					}
				}
				else
				{
					vBevel.Set(0.0,0.0,0.0);
				}

				pvPosition=v3iPosition.Next();
				if(IFX_TRUE==bBevelFront)
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fBevelDepth);
				}
				else
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, 0.0);
				}

				if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
				{
					pvPosition->Subtract(vBevel);
				}
				else
				{
					pvPosition->Add(vBevel);
				}

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else {
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals) {
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else {
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
				}
				uCurrentMeshVertexIndex++;

				pvPosition=v3iPosition.Next();
				if(IFX_TRUE==bBevelBack)
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fDepth+fBevelDepth);
				}
				else
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fDepth);
				}

				if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
				{
					pvPosition->Subtract(vBevel);
				}
				else
				{
					pvPosition->Add(vBevel);
				}

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else {
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals) {
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else {
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
				}
				uCurrentMeshVertexIndex++;
			}

			{
				pfFace=fiFace.Next();
				uCurrentFaceCount++;
				if(pExtruderProperties->bWindClockWise==IFX_TRUE)
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-4, uCurrentMeshVertexIndex-3);
				else
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-3, uCurrentMeshVertexIndex-4);

				pfFace=fiFace.Next();
				uCurrentFaceCount++;
				if(pExtruderProperties->bWindClockWise==IFX_TRUE)
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-3, uCurrentMeshVertexIndex-1);
				else
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-1, uCurrentMeshVertexIndex-3);

			}

			uVertexIndex+=2;
		}

		if(bBevel)
		for(uVertexIndex=0;uVertexIndex<uVertexCount;uVertexIndex+=2) {

			{
				pContour->Get(uVertexIndex, &vContourPosition, &vContourNormal);
				pContour->Get((uVertexCount+uVertexIndex-1)%uVertexCount, &vPrevContourPosition, &vPrevContourNormal);

				vNormal.Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0.0);
				vPrevNormal.Set((F32)vPrevContourNormal.x, (F32)vPrevContourNormal.y, 0.0);

				if(vNormal.IsApproximately(vPrevNormal,eps))
					vBevel=vNormal.Scale(fBevelDepth);
				else
				{
					F32 fTemp;
					IFXVector3 vTemp;
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						vTemp.CrossProduct(vPrevNormal,vNormal);
					}
					else
					{
						vTemp.CrossProduct(vNormal,vPrevNormal);
					}
					fTemp = IFXVector3::DotProduct(vTemp, vZDirection);
					if (  fTemp > 0.0)  {
						F32 fCosHalfAngle = (F32) sqrt( (1.0 + IFXVector3::DotProduct(vNormal,vPrevNormal)) / 2.0 );
						if(fCosHalfAngle < (F32) 1.0/MAX_BEVEL)
						{
							fCosHalfAngle = (F32) 1.0/MAX_BEVEL;
						}
						F32 fMag = (F32) fBevelDepth / fCosHalfAngle;

						IFXVector3 a,b,c;
						a.Subtract(vPrevNormal,vNormal);
						b.CrossProduct(a,IFXVector3(0,0,-1));
						c.Add(vPrevNormal,vNormal);
						vBevel.Add(b,c);

						vBevel.Normalize();
						vBevel.Scale(fMag);
					}
					else {
						vBevel=vNormal.Scale(fBevelDepth);
					}
				}

				pvPosition=v3iPosition.Next();
				pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, 0);

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else if( IFX_TRUE == bBevelFront)
				{
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else
					{
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
					pvNormal->Add(vZDirection);
					pvNormal->Normalize();
				}
				else
				{
						pvNormal->Set(0, 0, 1);
				}
				uCurrentMeshVertexIndex++;

				pvPosition=v3iPosition.Next();
				if( IFX_TRUE == bBevelFront)
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fBevelDepth);
				}
				else
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, 0);
				}

				if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
				{
					pvPosition->Subtract(vBevel);
				}
				else
				{
					pvPosition->Add(vBevel);
				}

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else if( IFX_TRUE == bBevelFront)
				{
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else
					{
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
					if(bRoundBevel==IFX_FALSE) {
						pvNormal->Add(vZDirection);
						pvNormal->Normalize();
					}
				}
				else
				{
						pvNormal->Set(0, 0, 1);
				}
				uCurrentMeshVertexIndex++;

			}

			{
				pContour->Get((uVertexIndex+1)%uVertexCount, &vContourPosition, &vContourNormal);
				pContour->Get((uVertexIndex+1+1)%uVertexCount, &vNextContourPosition, &vNextContourNormal);

				vNormal.Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0.0);
				vNextNormal.Set((F32)vNextContourNormal.x, (F32)vNextContourNormal.y, 0.0);

				if(vNormal.IsApproximately(vNextNormal,eps))
					vBevel=vNormal.Scale(fBevelDepth);
				else
				{
					F32 fTemp;
					IFXVector3 vTemp;
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						vTemp.CrossProduct(vNextNormal,vNormal);
					}
					else
					{
						vTemp.CrossProduct(vNormal,vNextNormal);
					}
					fTemp = IFXVector3::DotProduct(vTemp, vZDirection);
					if (  fTemp < 0.0)  {
						F32 fCosHalfAngle = (F32) sqrt( (1.0 + IFXVector3::DotProduct(vNormal,vNextNormal)) / 2.0 );
						if(fCosHalfAngle < (F32) 1.0/MAX_BEVEL)
						{
							fCosHalfAngle = (F32) 1.0/MAX_BEVEL;
						}
						F32 fMag = (F32) fBevelDepth / fCosHalfAngle;

						IFXVector3 a,b,c;
						a.Subtract(vNormal,vNextNormal);
						b.CrossProduct(a,IFXVector3(0,0,-1));
						c.Add(vNextNormal,vNormal);
						vBevel.Add(b,c);

						vBevel.Normalize();
						vBevel.Scale(fMag);
					}
					else {
						vBevel=vNormal.Scale(fBevelDepth);
					}
				}

				pvPosition=v3iPosition.Next();
				pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, 0);

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else if( IFX_TRUE == bBevelFront)
				{
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else
					{
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
					pvNormal->Add(vZDirection);
					pvNormal->Normalize();
				}
				else
				{
						pvNormal->Set(0, 0, 1);
				}
				uCurrentMeshVertexIndex++;

				pvPosition=v3iPosition.Next();
				if( IFX_TRUE == bBevelFront)
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, -fBevelDepth);
				}
				else
				{
					pvPosition->Set((F32)vContourPosition.x, (F32)vContourPosition.y, 0);
				}

				if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
				{
					pvPosition->Subtract(vBevel);
				}
				else
				{
					pvPosition->Add(vBevel);
				}

				pvNormal=v3iNormal.Next();
				if(pExtruderProperties->bNormals==IFX_FALSE)
					pvNormal->Set(0, 0, 0);
				else if( IFX_TRUE == bBevelFront)
				{
					if(pExtruderProperties->eNormalOrientation==IFXGlyphInverseNormals)
					{
						pvNormal->Set(-(F32)vContourNormal.x, -(F32)vContourNormal.y, 0);
					}
					else
					{
						pvNormal->Set((F32)vContourNormal.x, (F32)vContourNormal.y, 0);
					}
					if(bRoundBevel==IFX_FALSE) {
						pvNormal->Add(vZDirection);
						pvNormal->Normalize();
					}
				}
				else
				{
						pvNormal->Set(0, 0, 1);
				}
				uCurrentMeshVertexIndex++;

			}

			{
				pfFace=fiFace.Next();
				uCurrentFaceCount++;
				if(pExtruderProperties->bWindClockWise==IFX_TRUE)
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-4, uCurrentMeshVertexIndex-3);
				else
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-3, uCurrentMeshVertexIndex-4);

				pfFace=fiFace.Next();
				uCurrentFaceCount++;
				if(pExtruderProperties->bWindClockWise==IFX_TRUE)
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-3, uCurrentMeshVertexIndex-1);
				else
					pfFace->Set(uCurrentMeshVertexIndex-2, uCurrentMeshVertexIndex-1, uCurrentMeshVertexIndex-3);

			}
		}

		if(IFXSUCCESS(iResult)) {
			*ppMesh=pMesh;
		}

	}
	return iResult;
}

IFXRESULT CIFXContourExtruder::DetermineVertexCount(IFXContour* pContour, U32* pVertexCount, U32* pFaceCount) {
	IFXRESULT iResult=IFX_OK;

	if(pContour==NULL || pVertexCount==NULL || pFaceCount==NULL)
		iResult=IFX_E_INVALID_POINTER;

	if(IFXSUCCESS(iResult)) {

		U32 uVertexCount=0;

		iResult = pContour->GetCount(&uVertexCount);

		*pVertexCount=uVertexCount;
		*pFaceCount=uVertexCount;

		return iResult;
	}

	return iResult;
}
CIFXContourExtruder::CIFXContourExtruder() {
	m_uRefCount=0;
}

CIFXContourExtruder::~CIFXContourExtruder() {
}
