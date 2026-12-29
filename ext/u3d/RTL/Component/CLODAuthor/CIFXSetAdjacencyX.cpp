//***************************************************************************
//
//  Copyright (c) 2002 - 2006 Intel Corporation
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

#include "CIFXSetAdjacencyX.h"
#include "IFXCheckX.h"
#include "IFXCoreCIDs.h"

U32 CIFXSetAdjacencyX::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXSetAdjacencyX::Release()
{
	if ( !( --m_uRefCount ))
	{
		delete this;
		return 0;
	}
	return m_uRefCount;
}

IFXRESULT CIFXSetAdjacencyX::QueryInterface(IFXREFIID interfaceId, void** ppInterface)
{
	IFXRESULT rc = IFX_OK;
	if(ppInterface) {
		if (IID_IFXUnknown == interfaceId)
		{
			*ppInterface = (IFXUnknown*) this;
			this->AddRef();
		}
		else if (IID_IFXSetAdjacencyX == interfaceId)
		{
			*ppInterface = (IFXSetAdjacencyX*) this;
			this->AddRef();
		}
		else
		{
			*ppInterface = NULL;
			rc = IFX_E_UNSUPPORTED;
		}
	}
	else
	{
		rc = IFX_E_INVALID_POINTER;
	}

	IFXRETURN(rc);
}

void CIFXSetAdjacencyX::InitializeX(IFXAuthorCLODMesh* pAuthorCLODMesh)
{

	if(NULL != m_pAuthorCLODMesh)
	{
		IFXCHECKX(IFX_E_ALREADY_INITIALIZED);
	}

	if(NULL == pAuthorCLODMesh)
	{
		IFXCHECKX(IFX_E_INVALID_POINTER);
	}

	m_pAuthorCLODMesh = pAuthorCLODMesh;
	m_pAuthorCLODMesh->AddRef();

	m_uPositionSetArraySize = m_pAuthorCLODMesh->GetFinalMaxResolution();
	m_ppPositionSetArray = new IFXSetX*[m_uPositionSetArraySize];
	if(NULL == m_ppPositionSetArray)
	{
		IFXCHECKX(IFX_E_OUT_OF_MEMORY);
	}
	memset(m_ppPositionSetArray,0,m_uPositionSetArraySize*sizeof(IFXSetX*));
}

void CIFXSetAdjacencyX::AddX(U32 uPositionIndex, U32 uFaceIndex)
{

	if(uPositionIndex >= m_uPositionSetArraySize)
	{
		IFXCHECKX(IFX_E_INVALID_RANGE);
	}

	if(NULL == m_ppPositionSetArray[uPositionIndex])
	{
		IFXCHECKX(IFXCreateComponent(CID_IFXSetX,IID_IFXSetX,
			(void**)(m_ppPositionSetArray+uPositionIndex)));
	}

	m_ppPositionSetArray[uPositionIndex]->AddX(uFaceIndex);
}

void CIFXSetAdjacencyX::RemoveX(U32 uPositionIndex, U32 uFaceIndex)
{

	if(uPositionIndex >= m_uPositionSetArraySize)
	{
		IFXCHECKX(IFX_E_INVALID_RANGE);
	}

	if(NULL != m_ppPositionSetArray[uPositionIndex])
	{

		m_ppPositionSetArray[uPositionIndex]->RemoveX(uFaceIndex);
	}
}

void CIFXSetAdjacencyX::GetFaceSetX(U32 uPositionIndex, IFXSetX*& rpFaceSet)
{

	if(uPositionIndex >= m_uPositionSetArraySize)
	{
		IFXCHECKX(IFX_E_INVALID_RANGE);
	}

	if(NULL == m_ppPositionSetArray[uPositionIndex])
	{
		IFXCHECKX(IFXCreateComponent(CID_IFXSetX,IID_IFXSetX, (void**)(m_ppPositionSetArray+uPositionIndex)));
	}

	IFXRELEASE(rpFaceSet);
	rpFaceSet = m_ppPositionSetArray[uPositionIndex];
	rpFaceSet->AddRef();
}

void CIFXSetAdjacencyX::GetPositionSetX(IFXSetX& rFaceSet, IFXSetX*& rpPositionSet)
{

	IFXRELEASE(rpPositionSet);
	IFXCHECKX(IFXCreateComponent(CID_IFXSetX,IID_IFXSetX,(void**)&rpPositionSet));

	U32 uSize = 0;
	U32 i = 0;
	rFaceSet.GetSizeX(uSize);
	IFXAuthorFace face;
	for(i = 0; i < uSize; i++)
	{

		U32 uFaceIndex = 0;
		rFaceSet.GetMemberX(i,uFaceIndex);
		m_pAuthorCLODMesh->GetPositionFace(uFaceIndex, &face);

		rpPositionSet->AddX(face.VertexA());
		rpPositionSet->AddX(face.VertexB());
		rpPositionSet->AddX(face.VertexC());
	}
}

void CIFXSetAdjacencyX::GetNormalSetX(U32 uPositionIndex, U32 uNumFaces, IFXSetX*& rpNormalSet)
{

	IFXRELEASE(rpNormalSet);
	IFXCHECKX(IFXCreateComponent(CID_IFXSetX,IID_IFXSetX,(void**)&rpNormalSet));

	IFXDECLARELOCAL(IFXSetX,pFaceSet);
	GetFaceSetX(uPositionIndex,pFaceSet);

	U32 uSize = 0;
	U32 i = 0;
	pFaceSet->GetSizeX(uSize);
	IFXAuthorFace facePositionFace, faceNormalFace;
	for(i = 0; i < uSize; i++)
	{

		U32 uFaceIndex = 0;
		pFaceSet->GetMemberX(i,uFaceIndex);
		if(uFaceIndex < uNumFaces)
		{
			m_pAuthorCLODMesh->GetPositionFace(uFaceIndex, &facePositionFace);
			m_pAuthorCLODMesh->GetNormalFace(uFaceIndex, &faceNormalFace);

			if(uPositionIndex == facePositionFace.VertexA())
			{
				rpNormalSet->AddX(faceNormalFace.VertexA());
			}
			else if(uPositionIndex == facePositionFace.VertexB())
			{
				rpNormalSet->AddX(faceNormalFace.VertexB());
			}
			else if(uPositionIndex == facePositionFace.VertexC())
			{
				rpNormalSet->AddX(faceNormalFace.VertexC());
			}
			else
			{
				IFXASSERT(0);
			}
		}
	}
}

void CIFXSetAdjacencyX::GetDiffuseColorSetX(U32 uPositionIndex, IFXSetX*& rpDiffuseColorSet)
{

	IFXRELEASE(rpDiffuseColorSet);
	IFXCHECKX(IFXCreateComponent(CID_IFXSetX,IID_IFXSetX,(void**)&rpDiffuseColorSet));

	IFXDECLARELOCAL(IFXSetX,pFaceSet);
	GetFaceSetX(uPositionIndex,pFaceSet);

	U32 uSize = 0;
	U32 i = 0;
	pFaceSet->GetSizeX(uSize);
	IFXAuthorFace facePositionFace, faceDiffuseColorFace;
	for(i = 0; i < uSize; i++)
	{

		U32 uFaceIndex = 0;
		pFaceSet->GetMemberX(i,uFaceIndex);
		U32 uMaterialID = 0;
		IFXCHECKX(m_pAuthorCLODMesh->GetFaceMaterial(uFaceIndex, &uMaterialID));

		IFXAuthorMaterial material;
		IFXCHECKX(m_pAuthorCLODMesh->GetMaterial(uMaterialID,&material));

		if(material.m_uDiffuseColors)
		{
			IFXCHECKX(m_pAuthorCLODMesh->GetPositionFace(uFaceIndex, &facePositionFace));
			IFXCHECKX(m_pAuthorCLODMesh->GetDiffuseFace(uFaceIndex, &faceDiffuseColorFace));

			if(uPositionIndex == facePositionFace.VertexA())
			{
				rpDiffuseColorSet->AddX(faceDiffuseColorFace.VertexA());
			}
			else if(uPositionIndex == facePositionFace.VertexB())
			{
				rpDiffuseColorSet->AddX(faceDiffuseColorFace.VertexB());
			}
			else if(uPositionIndex == facePositionFace.VertexC())
			{
				rpDiffuseColorSet->AddX(faceDiffuseColorFace.VertexC());
			}
			else
			{
				IFXASSERT(0);
			}
		}
	}
}

void CIFXSetAdjacencyX::GetSpecularColorSetX(U32 uPositionIndex, IFXSetX*& rpSpecularColorSet)
{

	IFXRELEASE(rpSpecularColorSet);
	IFXCHECKX(IFXCreateComponent(CID_IFXSetX,IID_IFXSetX,(void**)&rpSpecularColorSet));

	IFXDECLARELOCAL(IFXSetX,pFaceSet);
	GetFaceSetX(uPositionIndex,pFaceSet);

	U32 uSize = 0;
	U32 i = 0;
	pFaceSet->GetSizeX(uSize);
	IFXAuthorFace facePositionFace, faceSpecularColorFace;
	for(i = 0; i < uSize; i++)
	{

		U32 uFaceIndex = 0;
		pFaceSet->GetMemberX(i,uFaceIndex);

		U32 uMaterialID = 0;
		IFXCHECKX(m_pAuthorCLODMesh->GetFaceMaterial(uFaceIndex, &uMaterialID));

		IFXAuthorMaterial material;
		IFXCHECKX(m_pAuthorCLODMesh->GetMaterial(uMaterialID,&material));

		if(material.m_uSpecularColors )
		{
			IFXCHECKX(m_pAuthorCLODMesh->GetPositionFace(uFaceIndex, &facePositionFace));
			IFXCHECKX(m_pAuthorCLODMesh->GetSpecularFace(uFaceIndex, &faceSpecularColorFace));

			if(uPositionIndex == facePositionFace.VertexA())
			{
				rpSpecularColorSet->AddX(faceSpecularColorFace.VertexA());
			}
			else if(uPositionIndex == facePositionFace.VertexB())
			{
				rpSpecularColorSet->AddX(faceSpecularColorFace.VertexB());
			}
			else if(uPositionIndex == facePositionFace.VertexC())
			{
				rpSpecularColorSet->AddX(faceSpecularColorFace.VertexC());
			}
			else
			{
				IFXASSERT(0);
			}
		}
	}
}

void CIFXSetAdjacencyX::GetTexCoordSetX(U32 uLayer, U32 uPositionIndex, IFXSetX*& rpTexCoordSet)
{

	IFXRELEASE(rpTexCoordSet);
	IFXCHECKX(IFXCreateComponent(CID_IFXSetX,IID_IFXSetX,(void**)&rpTexCoordSet));

	IFXDECLARELOCAL(IFXSetX,pFaceSet);
	GetFaceSetX(uPositionIndex,pFaceSet);

	U32 uSize = 0;
	U32 i = 0;
	pFaceSet->GetSizeX(uSize);
	IFXAuthorFace facePositionFace, faceTexCoordFace;
	for(i = 0; i < uSize; i++)
	{

		U32 uFaceIndex = 0;
		pFaceSet->GetMemberX(i,uFaceIndex);
		U32 uMaterialID = 0;
		IFXCHECKX(m_pAuthorCLODMesh->GetFaceMaterial(uFaceIndex, &uMaterialID));

		IFXAuthorMaterial material;
		IFXCHECKX(m_pAuthorCLODMesh->GetMaterial(uMaterialID,&material));

		if(material.m_uNumTextureLayers > uLayer)
		{

			IFXCHECKX(m_pAuthorCLODMesh->GetPositionFace(uFaceIndex, &facePositionFace));
			IFXCHECKX(m_pAuthorCLODMesh->GetTexFace(uLayer,uFaceIndex, &faceTexCoordFace));

			if(uPositionIndex == facePositionFace.VertexA())
			{
				rpTexCoordSet->AddX(faceTexCoordFace.VertexA());
			}
			else if(uPositionIndex == facePositionFace.VertexB())
			{
				rpTexCoordSet->AddX(faceTexCoordFace.VertexB());
			}
			else if(uPositionIndex == facePositionFace.VertexC())
			{
				rpTexCoordSet->AddX(faceTexCoordFace.VertexC());
			}
			else
			{
				IFXASSERT(0);
			}
		}
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXSetAdjacencyX_Factory(IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXSetAdjacencyX *pComponent = new CIFXSetAdjacencyX;

		if ( pComponent )
		{
			pComponent->AddRef();

			rc = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}
		else
		{
			rc = IFX_E_OUT_OF_MEMORY;
		}
	}
	else
	{
		rc = IFX_E_INVALID_POINTER;
	}

	return rc;
}

CIFXSetAdjacencyX::CIFXSetAdjacencyX() :
	IFXDEFINEMEMBER(m_pAuthorCLODMesh)
{
	m_uRefCount = 0;
	m_ppPositionSetArray = NULL;
	m_uPositionSetArraySize = 0;
}

CIFXSetAdjacencyX::~CIFXSetAdjacencyX()
{
	if(NULL != m_ppPositionSetArray)
	{
		U32 i;
		for ( i = 0 ; i < m_uPositionSetArraySize; i++)
		{
			IFXRELEASE(m_ppPositionSetArray[i]);
		}
		IFXDELETE_ARRAY(m_ppPositionSetArray);
	}
}
