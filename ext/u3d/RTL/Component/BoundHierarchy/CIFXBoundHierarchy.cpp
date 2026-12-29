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
//
//	CIFXBoundHierarchy.cpp
//
//	DESCRIPTION
//
//	NOTES
//
//***************************************************************************

#include "CIFXBoundHierarchy.h"
#include "CIFXBTree.h"
#include "CIFXBTreeNode.h"
#include "CIFXResultAllocator.h"
#include "CIFXCollisionResult.h"
#include "IFXMesh.h"

#define IFX_EPSILON 1e-6f
#define POS_INF 99999.0f;
#define NEG_INF -99999.0f;

CIFXBoundHierarchy::CIFXBoundHierarchy()
{

	m_uRefCount            = 0;

	m_pRoot                = NULL;
	m_pMeshGroup           = NULL;
	m_pVertexList          = NULL;
	m_pFreeList            = NULL;
	m_pCollisionResult[0]  = NULL;
	m_pCollisionResult[1]  = NULL;
	m_puPositionCounts     = NULL;
	m_puFaceCounts         = NULL;
	m_uModelIndex          = 1;
	m_uNumFaces            = 0;
	m_uNumVerts            = 0;
	m_uNumMeshes           = 0;

	m_vTranslation[0].Set(0,0,0);
	m_vTranslation[1].Set(0,0,0);

	m_vScaleFactor[0].Set(1,1,1);
	m_vScaleFactor[1].Set(1,1,1);

	m_mUnscaledWorldMatrix[0].Reset();
	m_mUnscaledWorldMatrix[1].Reset();

	m_mWorldMatrix[0].Reset();
	m_mWorldMatrix[1].Reset();

	m_mTransposeMatrix[0].Reset();
	m_mTransposeMatrix[1].Reset();
}

CIFXBoundHierarchy::~CIFXBoundHierarchy()
{
	IFXDELETE(m_pRoot);
	IFXDELETE_ARRAY(m_pVertexList);

	DeallocateResultList();

	IFXDELETE(m_pFreeList);

	IFXDELETE_ARRAY(m_puPositionCounts);
	IFXDELETE_ARRAY(m_puFaceCounts);
}

IFXRESULT IFXAPI_CALLTYPE CIFXBoundHierarchy_Factory(IFXREFIID riid, void **ppv)
{
	IFXRESULT result;

	if ( ppv )
	{

		CIFXBoundHierarchy *pBoundHierarchy = new CIFXBoundHierarchy;

		if ( pBoundHierarchy )
		{

			pBoundHierarchy->AddRef();

			result = pBoundHierarchy->QueryInterface( riid, ppv );

			pBoundHierarchy->Release();
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

U32 CIFXBoundHierarchy::AddRef(void)
{

	return ++m_uRefCount;
}

U32 CIFXBoundHierarchy::Release(void)
{

	if ( !( --m_uRefCount ) )
	{
		delete this;
		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXBoundHierarchy::QueryInterface( IFXREFIID interfaceId,
                                              void**    ppInterface )
{
	IFXRESULT result = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXUnknown* ) this;
		else if ( interfaceId == IID_IFXBoundHierarchy )
			*ppInterface = ( IFXBoundHierarchy* ) this;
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

void CIFXBoundHierarchy::DeallocateResultList()
{

	CIFXCollisionResult* pCollisionResult = m_pCollisionResult[0];

	while( pCollisionResult )
	{
		CIFXCollisionResult* pTmp = pCollisionResult->GetNext();

		m_pFreeList->Deallocate(pCollisionResult);

		pCollisionResult = pTmp;
	}

	m_pCollisionResult[0] = NULL;

	pCollisionResult = m_pCollisionResult[1];

	while( pCollisionResult )
	{
		CIFXCollisionResult* pTmp = pCollisionResult->GetNext();

		m_pFreeList->Deallocate(pCollisionResult);

		pCollisionResult = pTmp;
	}

	m_pCollisionResult[1] = NULL;

	m_uNumResults[0] = 0;
	m_uNumResults[1] = 0;
}

IFXRESULT CIFXBoundHierarchy::GetCollisionResultPointer(U32 uModelIndex, CIFXCollisionResult** ppResultPointer)
{
	IFXASSERT(uModelIndex == 0 || uModelIndex == 1);

	IFXRESULT result = IFX_OK;

	if( ppResultPointer )
		*ppResultPointer = m_pCollisionResult[uModelIndex];
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXBoundHierarchy::GetFaceCounts(U32** ppFaceCounts)
{
	IFXRESULT result = IFX_OK;

	if( ppFaceCounts )
		*ppFaceCounts = m_puFaceCounts;
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

void CIFXBoundHierarchy::GetMatrixComponents( U32           uIndex,
											  IFXVector3&   mTranslation,
											  IFXVector3&   mScaleFactor,
											  IFXMatrix4x4& mTargetMatrix )
{
	IFXASSERT(uIndex == 0 || uIndex == 1);

	mTargetMatrix = m_mUnscaledWorldMatrix[uIndex];
	mTranslation  = m_vTranslation[uIndex];
	mScaleFactor  = m_vScaleFactor[uIndex];
}

IFXRESULT CIFXBoundHierarchy::GetPositionCounts(U32** ppPositionCounts)
{
	IFXRESULT result = IFX_OK;

	if( ppPositionCounts )
		*ppPositionCounts = m_puPositionCounts;
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXBoundHierarchy::GetRoot(CIFXBTreeNode** ppRoot)
{
	IFXRESULT result = IFX_OK;

	if( ppRoot )
	{
		if( m_pRoot )
			*ppRoot = m_pRoot;
		else
			result = IFX_E_NOT_INITIALIZED;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

void CIFXBoundHierarchy::GetScaleFactor(U32 uIndex, IFXVector3& vScaleFactor)
{
	IFXASSERT(uIndex == 0 || uIndex == 1);

	vScaleFactor = m_vScaleFactor[uIndex];
}

void CIFXBoundHierarchy::GetTransposeMatrix(U32 uIndex, IFXMatrix4x4& mTransposeMatrix)
{
	IFXASSERT(uIndex == 0 || uIndex == 1);

	mTransposeMatrix = m_mTransposeMatrix[uIndex];
}

void CIFXBoundHierarchy::GetWorldMatrix( U32           uIndex,
										 IFXMatrix4x4& mWorldMatrix )
{
	IFXASSERT(uIndex == 0 || uIndex == 1);

	mWorldMatrix = m_mWorldMatrix[uIndex];
}

IFXRESULT CIFXBoundHierarchy::InitHierarchy( IFXMeshGroup* pMeshGroup,
											 IFXVector3**  ppVertexList )
{
	IFXRESULT result = IFX_OK;

	if( pMeshGroup && ppVertexList )
	{
		m_pVertexList = *ppVertexList;
		m_pMeshGroup  = pMeshGroup;

		m_uNumMeshes = m_pMeshGroup->GetNumMeshes();

		if( m_uNumMeshes > 0 )
		{
			IFXMesh *pMesh = NULL;
			U32      i;

			for(i=0; i<m_uNumMeshes; i++)
			{
				m_pMeshGroup->GetMesh(i, pMesh);

				if( pMesh )
				{
					m_uNumFaces += pMesh->GetNumFaces();
					m_uNumVerts += pMesh->GetNumVertices();
				}

				IFXRELEASE(pMesh);
			}

			if( m_uNumFaces > 0 )
			{

				m_uDepth = 0;

				m_uSplitType = MIDPOINT;

				m_uNumResults[0] = 0;
				m_uNumResults[1] = 0;

				m_pFreeList        = new CIFXResultAllocator(50, 50);
				m_pRoot            = new CIFXBTreeNode;
				m_puPositionCounts = new U32 [m_uNumMeshes];
				m_puFaceCounts     = new U32 [m_uNumMeshes];

				if( m_pFreeList &&  m_pRoot && m_puPositionCounts && m_puFaceCounts )
				{
					for(i=0; i<m_uNumMeshes; i++)
					{
						m_puPositionCounts[i] = (U32)-1;
						m_puFaceCounts[i]     = (U32)-1;
					}
				}
				else
				{

					IFXDELETE_ARRAY(m_puPositionCounts);
					IFXDELETE_ARRAY(m_puFaceCounts);
					IFXDELETE_ARRAY(m_pFreeList);
					IFXDELETE(m_pRoot);

					result = IFX_E_OUT_OF_MEMORY;
				}
			}
			else

				result = IFX_CANCEL;
		}
		else

			result = IFX_E_UNDEFINED;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXBoundHierarchy::IntersectBoxSphere( IFXBoundHierarchy* pHierarchy,
												  F32                 fRadiusSquared,
												  IFXVector3&        vSphereCentroid,
		 										  IFXVector3&        vContactPoint,
												  IFXVector3         vContactNormal[2] )
{
	IFXRESULT result = IFX_OK;

	if( pHierarchy )
	{

		DeallocateResultList();
		pHierarchy->DeallocateResultList();

		CIFXBTreeNode *pRootNode = NULL;
		result = pHierarchy->GetRoot(&pRootNode);

		if( pRootNode )
		{
			CIFXBTree bTree;

			result = bTree.IntersectBoxSphere( m_pRoot,
											   pRootNode,
											   fRadiusSquared,
											   vSphereCentroid,
											   vContactPoint,
											   vContactNormal );
		}
		else
			result = IFX_E_NOT_INITIALIZED;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXBoundHierarchy::IntersectHierarchy(IFXBoundHierarchy* pHierarchy)
{
	IFXRESULT result = IFX_OK;

	if( pHierarchy )
	{
		m_bCollisionFound = FALSE;

		DeallocateResultList();
		pHierarchy->DeallocateResultList();

		CIFXBTreeNode *pRootNode = NULL;
		pHierarchy->GetRoot(&pRootNode);

		if( pRootNode )
		{
			CIFXBTree bTree;
			bTree.IntersectTraverse(m_pRoot, pRootNode);

			if( m_bCollisionFound )
				result = IFX_TRUE;
			else
				result = IFX_FALSE;
		}
		else
			result = IFX_E_NOT_INITIALIZED;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXBoundHierarchy::IntersectHierarchyQuick( IFXBoundHierarchy* pHierarchy,
													   IFXVector3         vMin[2],
													   IFXVector3         vMax[2])
{
	IFXRESULT result = IFX_OK;

	if( pHierarchy )
	{

		DeallocateResultList();
		pHierarchy->DeallocateResultList();

		CIFXBTreeNode *pRootNode = NULL;
		result = pHierarchy->GetRoot(&pRootNode);

		if( pRootNode )
		{
			CIFXBTree bTree;

			result = bTree.IntersectTraverseQuick( m_pRoot,
												   pRootNode,
												   vMin,
												   vMax );
		}
		else
			result = IFX_E_NOT_INITIALIZED;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXBoundHierarchy::IntersectRay( IFXVector3& vOrigin,
										    IFXVector3& vDirection,
										    U32         uPickType,
											CIFXCollisionResult** ppResultPointer )
{
	IFXRESULT result = IFX_OK;

	if( ppResultPointer )
	{

		m_bCollisionFound = FALSE;

		DeallocateResultList();

		CIFXBTree bTree;
		result = bTree.IntersectRayTraverse(m_pRoot, vOrigin, vDirection, uPickType);

		*ppResultPointer = m_pCollisionResult[0];

		if( m_bCollisionFound )
			result = IFX_TRUE;
		else
			result = IFX_FALSE;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

void CIFXBoundHierarchy::SetMatrix(U32 uIndex, IFXMatrix4x4& mMatrix, IFXVector3& vScale)
{
	IFXASSERT(uIndex == 0 || uIndex == 1);

	m_uModelIndex = uIndex;

	m_mUnscaledWorldMatrix[m_uModelIndex]     = mMatrix;
	m_mUnscaledWorldMatrix[m_uModelIndex][12] = 0.0f;
	m_mUnscaledWorldMatrix[m_uModelIndex][13] = 0.0f;
	m_mUnscaledWorldMatrix[m_uModelIndex][14] = 0.0f;
	m_mUnscaledWorldMatrix[m_uModelIndex][15] = 1.0f;

	m_vTranslation[m_uModelIndex][0] = mMatrix[12];
	m_vTranslation[m_uModelIndex][1] = mMatrix[13];
	m_vTranslation[m_uModelIndex][2] = mMatrix[14];

	m_vScaleFactor[m_uModelIndex] = vScale;

	m_mWorldMatrix[m_uModelIndex] = mMatrix;
	m_mWorldMatrix[m_uModelIndex].Scale(vScale);

	m_mTransposeMatrix[m_uModelIndex].MakeIdentity();

	m_mTransposeMatrix[m_uModelIndex][0]  = mMatrix[0];
	m_mTransposeMatrix[m_uModelIndex][1]  = mMatrix[4];
	m_mTransposeMatrix[m_uModelIndex][2]  = mMatrix[8];

	m_mTransposeMatrix[m_uModelIndex][4]  = mMatrix[1];
	m_mTransposeMatrix[m_uModelIndex][5]  = mMatrix[5];
	m_mTransposeMatrix[m_uModelIndex][6]  = mMatrix[9];

	m_mTransposeMatrix[m_uModelIndex][8]  = mMatrix[2];
	m_mTransposeMatrix[m_uModelIndex][9]  = mMatrix[6];
	m_mTransposeMatrix[m_uModelIndex][10] = mMatrix[10];

}

IFXRESULT CIFXBoundHierarchy::SetResult( U32         uModelIndex,
										 U32         uMeshID,
										 U32         uFaceID,
										 IFXVector3& vIntersectPoint,
										 IFXVector3& vIntersectNormal )
{
	IFXRESULT result = IFX_OK;

	CIFXCollisionResult* pCollisionResult = m_pCollisionResult[uModelIndex];
	BOOL                 bFound = FALSE;

	while( pCollisionResult && !bFound )
	{
		if( (pCollisionResult->GetMeshID() == uMeshID) &&
			(pCollisionResult->GetFaceID() == uFaceID) )
		{
			bFound = TRUE;
			break;
		}
		else
			pCollisionResult = pCollisionResult->GetNext();
	}

	if( !bFound )
	{
		pCollisionResult = NULL;

		m_pFreeList->Allocate(&pCollisionResult);

		if( pCollisionResult )
		{
			(*pCollisionResult).SetIDs(uMeshID, uFaceID);
			(*pCollisionResult).SetIntersectPoint(vIntersectPoint);
			(*pCollisionResult).SetIntersectNormal(vIntersectNormal);

			if( !m_pCollisionResult[uModelIndex] )
				m_pCollisionResult[uModelIndex] = pCollisionResult;
			else
			{

				pCollisionResult->SetNext(m_pCollisionResult[uModelIndex]);
				m_pCollisionResult[uModelIndex] = pCollisionResult;
			}

			m_uNumResults[uModelIndex] ++;
			m_bCollisionFound = TRUE;
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}

	return result;
}

IFXRESULT CIFXBoundHierarchy::SetResult( U32        uMeshID,
										 U32        uFaceID,
										 IFXVector3 vVerts[3],
										 F32        fU,
										 F32        fV,
										 F32        fT )
{
	IFXRESULT result = IFX_OK;

	CIFXCollisionResult *pCollisionResult = NULL;

	result = m_pFreeList->Allocate(&pCollisionResult);

	if( IFXSUCCESS(result) )
	{
		(*pCollisionResult).SetIDs(uMeshID, uFaceID);
		(*pCollisionResult).SetUVTCoords(fU, fV, fT);
		(*pCollisionResult).SetVertices(vVerts[0], vVerts[1], vVerts[2]);

		if( !m_pCollisionResult[0] )
			m_pCollisionResult[0] = pCollisionResult;
		else
		{
			F32 fDistance = m_pCollisionResult[0]->GetDistance();

			if( IFXSUCCESS(result) )
			{

				if( fT < fDistance )
				{
					pCollisionResult->SetNext(m_pCollisionResult[0]);
					m_pCollisionResult[0] = pCollisionResult;
				}
				else
				{
					CIFXCollisionResult *pPrev    = m_pCollisionResult[0];
					CIFXCollisionResult *pCurrent = pPrev->GetNext();

					while( pCurrent && IFXSUCCESS(result) )
					{
						F32 fDistance = pCurrent->GetDistance();

						if( IFXSUCCESS(result) )
						{
							if( fT < fDistance )
								break;

							pCurrent = pCurrent->GetNext();
						}
					}

					pPrev->SetNext(pCollisionResult);
					pCollisionResult->SetNext(pCurrent);
				}
			}
		}

		m_uNumResults[0] ++;
	}

	return result;
}
