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

#include <stdio.h>

#include "IFXTQTTriangle.h"
#include "IFXTQTBaseTriangle.h"
#include "IFXSubdivisionManager.h"

IFXTQTAddress::Direction IFXTQTTriangle::m_usOpposite[3] =
{IFXTQTAddress::Right, IFXTQTAddress::Base, IFXTQTAddress::Left};

IFXTQTTriangle::IFXTQTTriangle()
{
}

IFXTQTTriangle::~IFXTQTTriangle()
{
}

IFXTQTLocality IFXTQTTriangle::LocateNeighborTriangle(IFXTQTAddress::Direction usDirection,
													  IFXTQTAddress *pNeighAddr, IFXTQTTriangle **ppNeighbor,
													  IFXTQTAddress::Direction *pOrientation)
{
	IFXTQTBaseTriangle  *pBaseNeighbor = NULL;

	*ppNeighbor = NULL;
	pNeighAddr->Reset();

	*pOrientation = IFXTQTAddress::UnDefined;

	if (m_address.Length() == 0)
	{
		m_pBaseTriangle->GetBaseNeighbor(usDirection, &pBaseNeighbor, pOrientation);
		*ppNeighbor = pBaseNeighbor;
		return DistalTriangle;
	}
	else
	{

		m_address.LocalNeighbor (usDirection, pNeighAddr);

		if (pNeighAddr->Faulted())
		{

			m_pBaseTriangle->GetBaseNeighbor(usDirection, &pBaseNeighbor, pOrientation);

			if (pBaseNeighbor)
			{

				m_address.DistalNeighbor(usDirection, *pOrientation, pNeighAddr);

				pBaseNeighbor->FindTriangle(pNeighAddr, ppNeighbor);
				return DistalTriangle;
			}
			else
				return UndefinedTriangle;
		}
		else
		{

			m_pBaseTriangle->FindTriangle(pNeighAddr, ppNeighbor);
			*pOrientation = m_usOpposite[usDirection];

			return LocalTriangle;
		}
	}
}

IFXTQTLocality IFXTQTTriangle::GetSubdivNeighbor (IFXSubdivisionManager *pSubdivMgr,
												  IFXTQTAddress::Direction usDirection, IFXAttributeNeighborhood *pNeighHood,
												  U32 uIndex)
{
	IFXTQTAddress   NeighAddr;

	IFXTQTTriangle *pNeighbor = NULL;
	IFXTQTAddress::Direction uReOrientedDirection = IFXTQTAddress::UnDefined;
	IFXTQTLocality locality = UndefinedTriangle;

	locality = LocateNeighborTriangle (usDirection, &NeighAddr, &pNeighbor, &uReOrientedDirection);

	if (!pNeighbor)
	{
		return UndefinedTriangle;
	}

#ifdef _DEBUG
	U32 uIterations = 0;
#endif
#define INFINITE_LOOP   100

	while (pNeighbor->m_address.Length() != NeighAddr.Length())
	{
		IFXASSERT (++uIterations < INFINITE_LOOP);

		pNeighbor->m_action = IFXAdaptiveMetric::Subdivide;
		IFXRESULT result = pNeighbor->SubdivideAdaptive (pSubdivMgr);

		if (result != IFX_OK)
		{
			return locality;
		}

		IFXTQTTriangle *pTempNeighbor;
		pNeighbor->FindTriangle (&NeighAddr, &pTempNeighbor);
		pNeighbor = pTempNeighbor;
	}

	if (pNeighbor && (NeighAddr.Length() == m_address.Length()) &&
		(uReOrientedDirection != IFXTQTAddress::UnDefined))
	{
		IFXTQTVertex *pVertex   = (pNeighbor)->m_pVertex[uReOrientedDirection];
		pNeighHood->PointAt(uIndex, pVertex, pNeighbor, &NeighAddr, uReOrientedDirection, locality);
	}

	return locality;
}

void IFXTQTTriangle::SubdivideLeaves(IFXSubdivisionManager *pSubdivMgr)
{
	if (m_bChildrenActive)
	{
		m_pChild[TQT_00]->SubdivideLeaves(pSubdivMgr);
		m_pChild[TQT_01]->SubdivideLeaves(pSubdivMgr);
		m_pChild[TQT_10]->SubdivideLeaves(pSubdivMgr);
		m_pChild[TQT_11]->SubdivideLeaves(pSubdivMgr);
	}
	else
	{
		SubdivideAdaptive(pSubdivMgr);
		return;
	}
}

void IFXTQTTriangle::FindCracks (IFXSubdivisionManager *pSubdivMgr)
{
	U32 uMaxRenderDepth;
	pSubdivMgr->GetInteger(IFXSubdivisionManager::MaxRenderDepth, &uMaxRenderDepth);

	if (m_bChildrenActive && (m_address.Length() < uMaxRenderDepth))
	{
		m_pChild[TQT_00]->FindCracks(pSubdivMgr);
		m_pChild[TQT_01]->FindCracks(pSubdivMgr);
		m_pChild[TQT_10]->FindCracks(pSubdivMgr);
		m_pChild[TQT_11]->FindCracks(pSubdivMgr);
	}
	else
	{
		IFXASSERT (m_pVertex[IFXTQTAddress::Left] && m_pVertex[IFXTQTAddress::Base] &&
			m_pVertex[IFXTQTAddress::Right]);

		DetectCrack(pSubdivMgr);
		return;
	}
}

IFXTQTVertex* IFXTQTTriangle::DetermineVertexOnCrackedSide(IFXTQTAddress::Direction crackDirection)
{
	IFXASSERT (m_pParentTriangle);
	if (!m_pParentTriangle)
		return NULL;

	IFXTQTTriangle *pCenterTriangle = m_pParentTriangle->m_pChild[TQT_10];

	IFXASSERT (pCenterTriangle);
	if (!pCenterTriangle)
		return NULL;

	IFXTQTVertex *pCrackVertex = pCenterTriangle->m_pVertex[crackDirection];

	IFXASSERT (pCrackVertex);
	return (pCrackVertex);
}

BOOL IFXTQTTriangle::IsCrackAcrossDiscontinuity(IFXTQTTriangle* pNeighborTriangle)
{
	IFXASSERT (m_pBaseTriangle);
	if (!m_pBaseTriangle)
		return IFX_FALSE;

	IFXASSERT (pNeighborTriangle);
	if (!pNeighborTriangle)
		return IFX_FALSE;

	IFXTQTBaseTriangle* pNeighborBaseTriangle = pNeighborTriangle->GetBaseTriangle();

	IFXASSERT (pNeighborBaseTriangle);
	if (!pNeighborBaseTriangle)
		return IFX_FALSE;

	U32 myMeshId, neighborsMeshId;

	m_pBaseTriangle->GetMeshIndex(&myMeshId);
	pNeighborBaseTriangle->GetMeshIndex(&neighborsMeshId);

	if ( myMeshId == neighborsMeshId)
		return IFX_FALSE;
	else
		return IFX_TRUE;
}

void  IFXTQTTriangle::AddCrackFillData (IFXSubdivisionManager *pSubdivMgr,
										IFXTQTAddress::Direction crackedSide,
										IFXTQTVertex *pCrackVertex,
										BOOL bDiscontinuity)
{

	if (crackedSide == IFXTQTAddress::UnDefined)
		return;

	IFXASSERT ((crackedSide >= IFXTQTAddress::Left) && (crackedSide <= IFXTQTAddress::Right));

	m_action = IFXAdaptiveMetric::Sustain;
	m_uNeighborCount++;

	IFXASSERT (m_uNeighborCount <= 6);
	IFXASSERT (pCrackVertex);

	m_bDiscontinuousCrack |= bDiscontinuity;

	if (m_uNeighborCount == 1)
	{
		m_pCrackVertex[0] = pCrackVertex;
		m_crackedSide[0] = crackedSide;
	}
	else if (m_uNeighborCount == 3)
	{
		m_pCrackVertex[1] = pCrackVertex;
		m_crackedSide[1] = crackedSide;

		if (IFXTQTAddress::m_usReOrient[m_crackedSide[0]+2] != m_crackedSide[1])
		{

			IFXTQTAddress::Direction    tempDirection;
			IFXTQTVertex       *pTempVertex;

			tempDirection = m_crackedSide[0];
			m_crackedSide[0] = m_crackedSide[1];
			m_crackedSide[1] = tempDirection;

			pTempVertex = m_pCrackVertex[0];
			m_pCrackVertex[0] = m_pCrackVertex[1];
			m_pCrackVertex[1] = pTempVertex;
		}
	}
	else if (m_uNeighborCount == 5)
	{

		m_action = IFXAdaptiveMetric::Subdivide;
		SubdivideAdaptive (pSubdivMgr);

	}

	IFXASSERT (m_uNeighborCount <= 6);
}

void IFXTQTTriangle::DetectCrack (IFXSubdivisionManager *pSubdivMgr)
{
	IFXTQTAddress      pAddress[3];
	IFXTQTTriangle     *pTriangle[3];
	IFXTQTAddress::Direction    reOrientation[3];

	LocateNeighborTriangle (IFXTQTAddress::Left, &pAddress[IFXTQTAddress::Left],
		&pTriangle[IFXTQTAddress::Left], &reOrientation[IFXTQTAddress::Left]);
	LocateNeighborTriangle (IFXTQTAddress::Base, &pAddress[IFXTQTAddress::Base],
		&pTriangle[IFXTQTAddress::Base], &reOrientation[IFXTQTAddress::Base]);
	LocateNeighborTriangle (IFXTQTAddress::Right, &pAddress[IFXTQTAddress::Right],
		&pTriangle[IFXTQTAddress::Right], &reOrientation[IFXTQTAddress::Right]);

	int leftDiff = 0, baseDiff = 0, rightDiff = 0;

	if ((pTriangle[IFXTQTAddress::Left])  &&
		(reOrientation[IFXTQTAddress::Left] != IFXTQTAddress::UnDefined))
	{
		leftDiff  = m_address.Length() - pTriangle[IFXTQTAddress::Left]->m_address.Length();
	}

	if ((pTriangle[IFXTQTAddress::Base])  &&
		(reOrientation[IFXTQTAddress::Base] != IFXTQTAddress::UnDefined))
	{
		baseDiff  = m_address.Length() - pTriangle[IFXTQTAddress::Base]->m_address.Length();
	}

	if ((pTriangle[IFXTQTAddress::Right]) &&
		(reOrientation[IFXTQTAddress::Right] != IFXTQTAddress::UnDefined))
	{
		rightDiff = m_address.Length() - pTriangle[IFXTQTAddress::Right]->m_address.Length();
	}

	IFXTQTVertex *pCrackVertex = NULL;

	if (leftDiff == 1)
	{
		IFXASSERT (m_pVertex[IFXTQTAddress::Right] && m_pVertex[IFXTQTAddress::Base]);

		pCrackVertex    = DetermineVertexOnCrackedSide(IFXTQTAddress::Right);
		BOOL bDiscontinuous = IsCrackAcrossDiscontinuity (pTriangle[IFXTQTAddress::Left]);

		m_action = IFXAdaptiveMetric::Sustain;

		pTriangle[IFXTQTAddress::Left]->AddCrackFillData(pSubdivMgr,
			reOrientation[IFXTQTAddress::Left], pCrackVertex, bDiscontinuous);
	}

	if (baseDiff == 1)
	{
		IFXASSERT (m_pVertex[IFXTQTAddress::Right] && m_pVertex[IFXTQTAddress::Left]);

		pCrackVertex    = DetermineVertexOnCrackedSide(IFXTQTAddress::Base);
		BOOL bDiscontinuous = IsCrackAcrossDiscontinuity (pTriangle[IFXTQTAddress::Base]);

		m_action = IFXAdaptiveMetric::Sustain;

		pTriangle[IFXTQTAddress::Base]->AddCrackFillData(pSubdivMgr,
			reOrientation[IFXTQTAddress::Base], pCrackVertex, bDiscontinuous);
	}

	if (rightDiff == 1)
	{
		IFXASSERT (m_pVertex[IFXTQTAddress::Base] && m_pVertex[IFXTQTAddress::Left]);

		pCrackVertex    = DetermineVertexOnCrackedSide(IFXTQTAddress::Left);
		BOOL bDiscontinuous = IsCrackAcrossDiscontinuity (pTriangle[IFXTQTAddress::Right]);

		m_action = IFXAdaptiveMetric::Sustain;

		pTriangle[IFXTQTAddress::Right]->AddCrackFillData(pSubdivMgr,
			reOrientation[IFXTQTAddress::Right], pCrackVertex, bDiscontinuous);
	}

}

void IFXTQTTriangle::ActivateParentTriangles()
{
	IFXTQTBaseTriangle *pBaseTriangle = GetBaseTriangle();

	U16     whichChild;
	U16     usDepth   = m_address.Length();
	IFXTQTTriangle *pChild    = pBaseTriangle;
	IFXTQTTriangle *pParent;

	int d;
	for ( d = usDepth - 1; ((d >= 0) && pChild); d--)
	{
		pParent     = pChild;
		whichChild  = m_address.GetIthPair(d);
		pChild    = pChild->m_pChild[whichChild];

		if (pChild)
			pParent->m_bChildrenActive   = IFX_TRUE;
	}
}

IFXRESULT IFXTQTTriangle::CreateSubdivisionChildren(IFXSubdivisionManager *pSubdivMgr, IFXAttributeNeighborhood pNeighHood[3])
{

	BOOL bAdaptiveEnabled;
	pSubdivMgr->GetBool(IFXSubdivisionManager::Adaptive, &bAdaptiveEnabled);

	if (!m_pChild[TQT_00])
	{
		if (!bAdaptiveEnabled || (bAdaptiveEnabled && (m_action == IFXAdaptiveMetric::Subdivide)))
		{

			int i;
			for (i = 0; i < 4; i++)
			{
				m_pChild[i] = pSubdivMgr->m_pTriangleAllocator->Allocate();
				IFXASSERT(m_pChild[i]);
				if (!m_pChild[i])
					return IFX_E_UNDEFINED;
				m_pChild[i]->Reset();
			}

			SametOrientation bMiddleTriangle = (SametOrientation) !m_bSametOrientation;

			IFXTQTAddress childAddress[4];
			for (i = TQT_00; i <= TQT_11; i++)
			{

				childAddress[i] = m_address;

				childAddress[i].PushLabel ((IFXTQTTriangleLabel) i);
			}

			IFXTQTVertex *pLeftMidpoint = pNeighHood[IFXTQTAddress::Left].GetMidpoint();
			IFXTQTVertex *pBaseMidpoint = pNeighHood[IFXTQTAddress::Base].GetMidpoint();
			IFXTQTVertex *pRightMidpoint = pNeighHood[IFXTQTAddress::Right].GetMidpoint();

			m_pChild[TQT_00]->Init (m_pBaseTriangle, this, childAddress[TQT_00], m_bSametOrientation,
				pRightMidpoint, m_pVertex[IFXTQTAddress::Base], pLeftMidpoint);

			m_pChild[TQT_01]->Init (m_pBaseTriangle, this, childAddress[TQT_01], m_bSametOrientation,
				pBaseMidpoint, pLeftMidpoint, m_pVertex[IFXTQTAddress::Right]);

			m_pChild[TQT_10]->Init (m_pBaseTriangle, this, childAddress[TQT_10], bMiddleTriangle,
				pRightMidpoint, pBaseMidpoint, pLeftMidpoint);

			m_pChild[TQT_11]->Init (m_pBaseTriangle, this, childAddress[TQT_11], m_bSametOrientation,
				m_pVertex[IFXTQTAddress::Left], pRightMidpoint, pBaseMidpoint);

			ActivateParentTriangles();

			m_bChildrenActive = IFX_TRUE;
			m_action = IFXAdaptiveMetric::Sustain;

		}

	}
	else
	{

		if (m_pChild[TQT_00] && m_pChild[TQT_01] && m_pChild[TQT_10] && m_pChild[TQT_11])
		{

			m_pChild[TQT_00]->Reset();
			m_pChild[TQT_00]->ResetRenderIndices();

			m_pChild[TQT_01]->Reset();
			m_pChild[TQT_01]->ResetRenderIndices();

			m_pChild[TQT_10]->Reset();
			m_pChild[TQT_10]->ResetRenderIndices();

			m_pChild[TQT_11]->Reset();
			m_pChild[TQT_11]->ResetRenderIndices();

			ActivateParentTriangles();

			m_bChildrenActive = IFX_TRUE;
			m_action = IFXAdaptiveMetric::Sustain;
		}
		else
		{
			IFXASSERT (IFX_FALSE);
		}
	}

	return IFX_OK;
}

IFXRESULT IFXTQTTriangle::SubdivideAdaptive (IFXSubdivisionManager *pSubdivMgr)
{
	ResetRenderIndices();

	BOOL bAdaptiveEnabled;
	pSubdivMgr->GetBool(IFXSubdivisionManager::Adaptive, &bAdaptiveEnabled);
	if (bAdaptiveEnabled && (m_action != IFXAdaptiveMetric::Subdivide))
		return IFX_OK;

	U32 uMaxComputeDepth;
	pSubdivMgr->GetInteger(IFXSubdivisionManager::MaxComputeDepth, &uMaxComputeDepth);
	if (m_address.Length() >= uMaxComputeDepth)
		return IFX_OK;

	IFXButterflyScheme *pButterflyScheme;
	pButterflyScheme = pSubdivMgr->GetSubdivisionScheme();

	IFXAttributeNeighborhood    pNeighHood[3];
	pButterflyScheme->GatherEdgeNeighborhood(this, IFXTQTAddress::Left, &pNeighHood[IFXTQTAddress::Left]);
	pButterflyScheme->GatherEdgeNeighborhood(this, IFXTQTAddress::Base, &pNeighHood[IFXTQTAddress::Base]);
	pButterflyScheme->GatherEdgeNeighborhood(this, IFXTQTAddress::Right, &pNeighHood[IFXTQTAddress::Right]);

	IFXTQTVertex *pVertex;
	if (!pNeighHood[IFXTQTAddress::Left].GetMidpoint())
	{
		pVertex = pSubdivMgr->m_pVertexAllocator->Allocate();
		if (!pVertex)
			return IFX_E_UNDEFINED;
		pVertex->m_uRenderIndex = IFXTQTVertex::NotLabeled;
		pNeighHood[IFXTQTAddress::Left].SetMidpoint(pVertex);

		pButterflyScheme->SubdivideEdge(&pNeighHood[IFXTQTAddress::Left]);
	}
	else
		pSubdivMgr->m_pVertexAllocator->IncRefCount(pNeighHood[IFXTQTAddress::Left].GetMidpoint());

	if (!pNeighHood[IFXTQTAddress::Base].GetMidpoint())
	{
		pVertex = pSubdivMgr->m_pVertexAllocator->Allocate();
		if (!pVertex)
			return IFX_E_UNDEFINED;
		pVertex->m_uRenderIndex = IFXTQTVertex::NotLabeled;
		pNeighHood[IFXTQTAddress::Base].SetMidpoint(pVertex);

		pButterflyScheme->SubdivideEdge(&pNeighHood[IFXTQTAddress::Base]);
	}
	else
		pSubdivMgr->m_pVertexAllocator->IncRefCount(pNeighHood[IFXTQTAddress::Base].GetMidpoint());

	if (!pNeighHood[IFXTQTAddress::Right].GetMidpoint())
	{
		pVertex = pSubdivMgr->m_pVertexAllocator->Allocate();
		if (!pVertex)
			return IFX_E_UNDEFINED;
		pVertex->m_uRenderIndex = IFXTQTVertex::NotLabeled;
		pNeighHood[IFXTQTAddress::Right].SetMidpoint(pVertex);

		pButterflyScheme->SubdivideEdge(&pNeighHood[IFXTQTAddress::Right]);
	}
	else
		pSubdivMgr->m_pVertexAllocator->IncRefCount(pNeighHood[IFXTQTAddress::Right].GetMidpoint());

	IFXRESULT result = CreateSubdivisionChildren(pSubdivMgr, pNeighHood);

	return result;

}

void IFXTQTTriangle::ResetAndRelease(IFXSubdivisionManager *pSubdivMgr)
{
	if (m_pChild[TQT_00])
	{

		m_pChild[TQT_00]->ResetAndRelease(pSubdivMgr);
		m_pChild[TQT_01]->ResetAndRelease(pSubdivMgr);
		m_pChild[TQT_10]->ResetAndRelease(pSubdivMgr);
		m_pChild[TQT_11]->ResetAndRelease(pSubdivMgr);

		m_bChildrenActive = IFX_FALSE;
		m_uNeighborCount = 0;
		m_bDiscontinuousCrack = IFX_FALSE;
		m_pCrackVertex[0] = NULL;
		m_pCrackVertex[1] = NULL;
		m_crackedSide[0] = IFXTQTAddress::UnDefined;
		m_crackedSide[1] = IFXTQTAddress::UnDefined;
		m_action = IFXAdaptiveMetric::Sustain;

		pSubdivMgr->m_pTriangleAllocator->Deallocate(m_pChild[TQT_00]);
		pSubdivMgr->m_pTriangleAllocator->Deallocate(m_pChild[TQT_01]);
		pSubdivMgr->m_pTriangleAllocator->Deallocate(m_pChild[TQT_10]);
		pSubdivMgr->m_pTriangleAllocator->Deallocate(m_pChild[TQT_11]);

		m_pChild[TQT_00] = NULL;
		m_pChild[TQT_01] = NULL;
		m_pChild[TQT_10] = NULL;
		m_pChild[TQT_11] = NULL;
	}

	{

		m_bChildrenActive = IFX_FALSE;
		m_uNeighborCount = 0;
		m_pCrackVertex[0] = NULL;
		m_pCrackVertex[1] = NULL;
		m_crackedSide[0] = IFXTQTAddress::UnDefined;
		m_crackedSide[1] = IFXTQTAddress::UnDefined;
		m_action = IFXAdaptiveMetric::Sustain;

		ReleaseVertices(pSubdivMgr);
	}

}

void IFXTQTTriangle::ConsolidateLevel(U32 uLevel)
{
	if (m_bChildrenActive)
	{
		if (m_address.Length() < (uLevel-1) )
		{

			m_pChild[TQT_00]->ConsolidateLevel(uLevel);
			m_pChild[TQT_01]->ConsolidateLevel(uLevel);
			m_pChild[TQT_10]->ConsolidateLevel(uLevel);
			m_pChild[TQT_11]->ConsolidateLevel(uLevel);
		}
		else
		{
			if (m_address.Length() == (uLevel-1))
			{

				m_pChild[TQT_00]->ResetRenderIndices();
				m_pChild[TQT_01]->ResetRenderIndices();
				m_pChild[TQT_10]->ResetRenderIndices();
				m_pChild[TQT_11]->ResetRenderIndices();

				m_bChildrenActive = IFX_FALSE;
				m_uNeighborCount = 0;
				m_action = IFXAdaptiveMetric::Sustain;

				m_pChild[TQT_00]->m_action = IFXAdaptiveMetric::Sustain;
				m_pChild[TQT_01]->m_action = IFXAdaptiveMetric::Sustain;
				m_pChild[TQT_10]->m_action = IFXAdaptiveMetric::Sustain;
				m_pChild[TQT_11]->m_action = IFXAdaptiveMetric::Sustain;
			}
		}
	}

	else if (uLevel == 1)
	{

		m_bChildrenActive = IFX_FALSE;
		m_uNeighborCount = 0;
		m_bDiscontinuousCrack = IFX_FALSE;
		m_action = IFXAdaptiveMetric::Sustain;
	}
}

void IFXTQTTriangle::ReleaseVertices(IFXSubdivisionManager *pSubdivMgr)
{
	if (m_address.Length() != 0)
	{
		if (m_address.GetIthPair(0) == TQT_10)
		{
			if (m_pVertex[IFXTQTAddress::Left])
				pSubdivMgr->m_pVertexAllocator->Deallocate(m_pVertex[IFXTQTAddress::Left]);
			if (m_pVertex[IFXTQTAddress::Base])
				pSubdivMgr->m_pVertexAllocator->Deallocate(m_pVertex[IFXTQTAddress::Base]);
			if (m_pVertex[IFXTQTAddress::Right])
				pSubdivMgr->m_pVertexAllocator->Deallocate(m_pVertex[IFXTQTAddress::Right]);
		}

		m_pVertex[IFXTQTAddress::Left] = NULL;
		m_pVertex[IFXTQTAddress::Base] = NULL;
		m_pVertex[IFXTQTAddress::Right] = NULL;
	}

	m_action = IFXAdaptiveMetric::Sustain;
}

BOOL IFXTQTTriangle::Consolidate(IFXSubdivisionManager *pSubdivMgr)
{

	if (m_bChildrenActive)
	{

		BOOL b00 = m_pChild[TQT_00]->Consolidate(pSubdivMgr);
		BOOL b01 = m_pChild[TQT_01]->Consolidate(pSubdivMgr);
		BOOL b10 = m_pChild[TQT_10]->Consolidate(pSubdivMgr);
		BOOL b11 = m_pChild[TQT_11]->Consolidate(pSubdivMgr);

		if (b00 && b01 && b10 & b11)
		{

			m_bChildrenActive = IFX_FALSE;
			m_action = IFXAdaptiveMetric::Sustain;

			m_pChild[TQT_00]->ReleaseVertices(pSubdivMgr);
			m_pChild[TQT_01]->ReleaseVertices(pSubdivMgr);
			m_pChild[TQT_10]->ReleaseVertices(pSubdivMgr);
			m_pChild[TQT_11]->ReleaseVertices(pSubdivMgr);

			pSubdivMgr->m_pTriangleAllocator->Deallocate(m_pChild[TQT_00]);
			pSubdivMgr->m_pTriangleAllocator->Deallocate(m_pChild[TQT_01]);
			pSubdivMgr->m_pTriangleAllocator->Deallocate(m_pChild[TQT_10]);
			pSubdivMgr->m_pTriangleAllocator->Deallocate(m_pChild[TQT_11]);

			m_pChild[TQT_00] = NULL;
			m_pChild[TQT_01] = NULL;
			m_pChild[TQT_10] = NULL;
			m_pChild[TQT_11] = NULL;
		}

		return IFX_FALSE;
	}
	else
	{
		if (m_action == IFXAdaptiveMetric::Consolidate)
		{

			IFXTQTAddress      pAddress[3];
			IFXTQTTriangle     *pTriangle[3];
			IFXTQTAddress::Direction    reOrientation[3];

			  LocateNeighborTriangle (IFXTQTAddress::Left,
				&pAddress[IFXTQTAddress::Left], &pTriangle[IFXTQTAddress::Left],
				&reOrientation[IFXTQTAddress::Left]);
			  LocateNeighborTriangle (IFXTQTAddress::Base,
				&pAddress[IFXTQTAddress::Base], &pTriangle[IFXTQTAddress::Base],
				&reOrientation[IFXTQTAddress::Base]);
			  LocateNeighborTriangle (IFXTQTAddress::Right,
				&pAddress[IFXTQTAddress::Right], &pTriangle[IFXTQTAddress::Right],
				&reOrientation[IFXTQTAddress::Right]);

			if (pTriangle[IFXTQTAddress::Left] && pTriangle[IFXTQTAddress::Left]->m_bChildrenActive)
				return IFX_FALSE;
			else if (pTriangle[IFXTQTAddress::Base] && pTriangle[IFXTQTAddress::Base]->m_bChildrenActive)
				return IFX_FALSE;
			else if (pTriangle[IFXTQTAddress::Right] && pTriangle[IFXTQTAddress::Right]->m_bChildrenActive)
				return IFX_FALSE;

			return IFX_TRUE;
		}
		else
			return IFX_FALSE;
	}
}

U32 IFXTQTTriangle::CaptureCrackFillTriangles(IFXSubdivisionManager *pSubdivMgr)
{
	IFXTQTVertex *pFillVertex[3];

	if (m_uNeighborCount == 2)
	{
		IFXASSERT (m_pCrackVertex[0]);

		pFillVertex[0] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+2 ] ];
		pFillVertex[2] = m_pCrackVertex[0];
		pFillVertex[1] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0] ] ];
		pSubdivMgr->AddRenderCrackFillTriangle(this, pFillVertex, m_bSametOrientation);

		pFillVertex[0] = pFillVertex[2];

		pFillVertex[2] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0] + 1 ] ];
		pSubdivMgr->AddRenderCrackFillTriangle(this, pFillVertex, m_bSametOrientation);

		return 2;
	}

	else if (m_uNeighborCount == 4)
	{
		IFXASSERT (m_pCrackVertex[0] && m_pCrackVertex[1]);

		pFillVertex[0] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+2 ] ];
		pFillVertex[2] = m_pCrackVertex[0];
		pFillVertex[1] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0] ] ];
		pSubdivMgr->AddRenderCrackFillTriangle(this, pFillVertex, m_bSametOrientation);

		pFillVertex[0] = pFillVertex[2];

		pFillVertex[2] = m_pCrackVertex[1];
		pSubdivMgr->AddRenderCrackFillTriangle(this, pFillVertex, m_bSametOrientation);

		pFillVertex[1] = pFillVertex[2];
		pFillVertex[2] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0] + 1 ] ];
		pSubdivMgr->AddRenderCrackFillTriangle(this, pFillVertex, m_bSametOrientation);
		return 3;
	}

	else
	{
		IFXASSERT (IFX_FALSE);
		return 0;
	}
}

U32 IFXTQTTriangle::CaptureCrackFillTrianglesOnDiscontinuity(IFXSubdivisionManager *pSubdivMgr)
{
	IFXTQTVertex *pFillVertex[3];

	IFXTQTVertex pDisconVertex[2];

	if (m_uNeighborCount == 2)
	{
		if (!m_pCrackVertex[0])
			return 0;

		pDisconVertex[0].m_uRenderIndex = IFXTQTVertex::NotLabeled;
		pDisconVertex[0].m_position = m_pCrackVertex[0]->m_position;
		pDisconVertex[0].m_normal.Add(
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+2 ] ]->m_normal,
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+1 ] ]->m_normal);
		pDisconVertex[0].m_normal.Scale(0.5f);
		pDisconVertex[0].m_texCoord.Add(
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+2 ] ]->m_texCoord,
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+1 ] ]->m_texCoord);
		pDisconVertex[0].m_texCoord.Scale(0.5f);

		pFillVertex[0] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+2 ] ];
		pFillVertex[2] = &pDisconVertex[0];
		pFillVertex[1] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0] ] ];
		pSubdivMgr->AddRenderCrackFillTriangle(this, pFillVertex, m_bSametOrientation);

		pFillVertex[0] = pFillVertex[2];

		pFillVertex[2] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0] + 1 ] ];
		pSubdivMgr->AddRenderCrackFillTriangle(this, pFillVertex, m_bSametOrientation);

		m_pCrackVertex[0] = NULL;
		m_pCrackVertex[1] = NULL;
		return 2;
	}

	else if (m_uNeighborCount == 4)
	{
		if (!m_pCrackVertex[0] || !m_pCrackVertex[1])
			return 0;

		pDisconVertex[0].m_uRenderIndex = IFXTQTVertex::NotLabeled;
		pDisconVertex[0].m_position = m_pCrackVertex[0]->m_position;
		pDisconVertex[0].m_normal.Add(
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+2 ] ]->m_normal,
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+1 ] ]->m_normal);
		pDisconVertex[0].m_normal.Scale(0.5f);
		pDisconVertex[0].m_texCoord.Add(
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+2 ] ]->m_texCoord,
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+1 ] ]->m_texCoord);
		pDisconVertex[0].m_texCoord.Scale(0.5f);

		pDisconVertex[1].m_uRenderIndex = IFXTQTVertex::NotLabeled;
		pDisconVertex[1].m_position = m_pCrackVertex[1]->m_position;
		pDisconVertex[1].m_normal = m_pCrackVertex[1]->m_normal;
		pDisconVertex[1].m_normal.Add(
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[1]+2 ] ]->m_normal,
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[1]+1 ] ]->m_normal);
		pDisconVertex[1].m_normal.Scale(0.5f);
		pDisconVertex[1].m_texCoord.Add(
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[1]+2 ] ]->m_texCoord,
			m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[1]+1 ] ]->m_texCoord);
		pDisconVertex[1].m_texCoord.Scale(0.5f);

		pFillVertex[0] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0]+2 ] ];
		pFillVertex[2] = &pDisconVertex[0];
		pFillVertex[1] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0] ] ];
		pSubdivMgr->AddRenderCrackFillTriangle(this, pFillVertex, m_bSametOrientation);

		pFillVertex[0] = pFillVertex[2];

		pFillVertex[2] = &pDisconVertex[1];
		pSubdivMgr->AddRenderCrackFillTriangle(this, pFillVertex, m_bSametOrientation);

		pFillVertex[1] = pFillVertex[2];
		pFillVertex[2] = m_pVertex[ IFXTQTAddress::m_usReOrient[ m_crackedSide[0] + 1 ] ];
		pSubdivMgr->AddRenderCrackFillTriangle(this, pFillVertex, m_bSametOrientation);

		m_pCrackVertex[0] = NULL;
		m_pCrackVertex[1] = NULL;
		return 3;
	}

	else
	{
		IFXASSERT (IFX_FALSE);
		return 0;
	}
}

void IFXTQTTriangle::GatherRenderData(IFXSubdivisionManager *pSubdivMgr, U16 usDepth)
{
	if (m_bChildrenActive && usDepth)
	{

		m_pChild[TQT_00]->GatherRenderData (pSubdivMgr, usDepth-1);
		m_pChild[TQT_01]->GatherRenderData (pSubdivMgr, usDepth-1);
		m_pChild[TQT_10]->GatherRenderData (pSubdivMgr, usDepth-1);
		m_pChild[TQT_11]->GatherRenderData (pSubdivMgr, usDepth-1);
	}
	else
	{

		if (m_uNeighborCount)
		{
			U32 uMaxRenderDepth;
			pSubdivMgr->GetInteger(IFXSubdivisionManager::MaxRenderDepth, &uMaxRenderDepth);

			if (usDepth <= uMaxRenderDepth)
			{
				if (m_bDiscontinuousCrack)
					CaptureCrackFillTrianglesOnDiscontinuity(pSubdivMgr);
				else
					CaptureCrackFillTriangles(pSubdivMgr);
			}

			else
			{
				pSubdivMgr->AddRenderTriangle(this);
			}
		}
		else
		{
			pSubdivMgr->AddRenderTriangle(this);
		}
	}
}

void IFXTQTTriangle::Debug(IFXSubdivisionManager *pSubdivMgr, U32 usDepth)
{
	if (m_bChildrenActive && usDepth)
	{

		m_pChild[TQT_00]->Debug (pSubdivMgr, usDepth-1);
		m_pChild[TQT_01]->Debug (pSubdivMgr, usDepth-1);
		m_pChild[TQT_10]->Debug (pSubdivMgr, usDepth-1);
		m_pChild[TQT_11]->Debug (pSubdivMgr, usDepth-1);
	}
	else
	{

		IFXVector3 center;
		center = m_pVertex[IFXTQTAddress::Left]->m_position;
		center.Add(m_pVertex[IFXTQTAddress::Base]->m_position);
		center.Add(m_pVertex[IFXTQTAddress::Right]->m_position);

		center.Scale (0.333333333f);

		IFXVector3 color;
		color.Set(1.0f, 1.0f, 1.0f);

		char pString[256];
		sprintf (pString, "%d, %d, %d", m_uNeighborCount, m_pBaseTriangle->m_usId, m_address.Address());

	}
}

#define INFINITE_RECURSION_PROBABLE 10

void IFXTQTTriangle::ResetMarkers(U32 depth)
{
	IFXASSERT (depth < INFINITE_RECURSION_PROBABLE);

	if (depth >= INFINITE_RECURSION_PROBABLE)
		return;

	if (m_bChildrenActive)
	{
		IFXASSERT (m_pChild[TQT_00]);
		IFXASSERT (m_pChild[TQT_01]);
		IFXASSERT (m_pChild[TQT_10]);
		IFXASSERT (m_pChild[TQT_11]);

		m_pChild[TQT_00]->ResetMarkers(depth + 1);
		m_pChild[TQT_01]->ResetMarkers(depth + 1);
		m_pChild[TQT_10]->ResetMarkers(depth + 1);
		m_pChild[TQT_11]->ResetMarkers(depth + 1);
	}

	m_uNeighborCount = 0;
	m_bDiscontinuousCrack = IFX_FALSE;

	IFXASSERT(m_pVertex[IFXTQTAddress::Left] && m_pVertex[IFXTQTAddress::Right] &&
		m_pVertex[IFXTQTAddress::Base]);

	m_pVertex[IFXTQTAddress::Left]->m_uRenderIndex = IFXTQTVertex::NotLabeled;
	m_pVertex[IFXTQTAddress::Base]->m_uRenderIndex = IFXTQTVertex::NotLabeled;
	m_pVertex[IFXTQTAddress::Right]->m_uRenderIndex = IFXTQTVertex::NotLabeled;
}
