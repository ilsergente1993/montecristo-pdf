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
#include "IFXButterflyScheme.h"
#include "IFXButterflyMask.h"
#include "IFXBFMaskLayout.h"
#include "IFXAttributeNeighborhood.h"
#include "IFXSubdivisionManager.h"

IFXButterflyScheme::IFXButterflyScheme()
{
    m_pSubdivMgr = NULL;
	int i;
    for (i = 0; i < BUTTERFLY_NUM_MASK_LAYOUTS; i++)
        m_pMaskLayout[i] = NULL;

    for (i = 0; i < BUTTERFLY_NUM_MASKS; i++)
        m_pMask[i] = NULL;

    m_pMaskLayout[BFCorner]         = new IFXBFCornerLayout;        if (!m_pMaskLayout[BFCorner]) return;
    m_pMaskLayout[BFBoundary]       = new IFXBFBoundaryLayout;      if (!m_pMaskLayout[BFBoundary]) return;
    m_pMaskLayout[BFNearBoundary]   = new IFXBFNearBoundaryLayout;  if (!m_pMaskLayout[BFNearBoundary]) return;
    m_pMaskLayout[BFNearBoundaryJustAverage]   = new IFXBFNearBoundaryJustAvgLayout;  if (!m_pMaskLayout[BFNearBoundaryJustAverage]) return;
    m_pMaskLayout[BFContinous]      = new IFXBFContinuousLayout;    if (!m_pMaskLayout[BFContinous]) return;

    m_pMask[BFMask2D]               = new IFXButterflyMask2D;       if (!m_pMask[BFMask2D]) return;
    m_pMask[BFMask3D]               = new IFXButterflyMask3D;       if (!m_pMask[BFMask3D]) return;
    m_pMask[BFMask3DNormal]         = new IFXButterflyMask3DNormal; if (!m_pMask[BFMask3DNormal]) return;
}

IFXButterflyScheme::~IFXButterflyScheme()
{

	int i;
    for (i = 0; i < BUTTERFLY_NUM_MASK_LAYOUTS; i++)
    {
       if (m_pMaskLayout[i])
       {
           delete m_pMaskLayout[i];
           m_pMaskLayout[i] = NULL;
       }
    }

    for (i = 0; i < BUTTERFLY_NUM_MASKS; i++)
    {
        if (m_pMask[i])
        {
            delete m_pMask[i];
            m_pMask[i] = NULL;
        }
    }
}

void IFXButterflyScheme::GatherEdgeNeighborhood(IFXTQTTriangle *pCntrTriangle,
                                                IFXTQTAddress::Direction usDirection,
                                                IFXAttributeNeighborhood *pNeighHood)
{

    pNeighHood->Reset();

    IFXTQTAddress::Direction uLeft, uBase, uRight;
    uRight  = usDirection;
    uLeft   = IFXTQTAddress::m_usReOrient[usDirection + 1];
    uBase   = IFXTQTAddress::m_usReOrient[usDirection + 2];

    IFXTQTVertex **ppVertex;
    ppVertex = pCntrTriangle->GetVertices();

    pNeighHood->PointAt(0, ppVertex[uLeft]);
    pNeighHood->PointAt(1, ppVertex[uBase]);
    pNeighHood->PointAt(2, ppVertex[uRight]);

    IFXTQTLocality locality;

    pCntrTriangle->GetSubdivNeighbor (m_pSubdivMgr, uLeft,  pNeighHood, 4);
    pCntrTriangle->GetSubdivNeighbor (m_pSubdivMgr, uBase,  pNeighHood, 5);
    locality = pCntrTriangle->GetSubdivNeighbor (m_pSubdivMgr, uRight, pNeighHood, 3);

    IFXTQTAddress::Direction uDirectionA;
    IFXTQTAddress::Direction uDirectionB;
    IFXTQTTriangle *pTriangle;

    if (pNeighHood->VertexPresent(3))
    {
        pTriangle = pNeighHood->GetTriangle(3);
		uDirectionA = pNeighHood->ReOrient(3, IFXTQTAddress::Left);

        if (locality == DistalTriangle)
        {
            IFXTQTBaseTriangle*             pBaseTriangle   = pTriangle->GetBaseTriangle();
            IFXEdgeContinuityDescriptor*    pEdgeDescr      = pBaseTriangle->GetEdgeDescriptor(uDirectionA);

            if (pEdgeDescr->AllAttributes)
			{
                pNeighHood->MarkDiscontinuous(true);
			}
        }

        IFXTQTVertex *pVertex;
        pTriangle->GetMidPoint(uDirectionA, &pVertex);

        if (pVertex && !pNeighHood->Discontinuous())
        {
            pNeighHood->SetMidpoint(pVertex);
            return;
        }

        if (pTriangle->GetSametOrientation() == IFXTQTTriangle::TipUp)
        {
            uDirectionA = pNeighHood->ReOrient (3, IFXTQTAddress::Base);
            uDirectionB = pNeighHood->ReOrient (3, IFXTQTAddress::Right);
        }
        else
        {
            uDirectionA = pNeighHood->ReOrient (3, IFXTQTAddress::Base);
            uDirectionB = pNeighHood->ReOrient (3, IFXTQTAddress::Right);
        }

        pTriangle->GetSubdivNeighbor (m_pSubdivMgr, uDirectionA, pNeighHood, 7);
        pTriangle->GetSubdivNeighbor (m_pSubdivMgr, uDirectionB, pNeighHood, 6);
    }

    if (pNeighHood->VertexPresent(4))
    {
        pTriangle = pNeighHood->GetTriangle(4);
        if (pTriangle->GetSametOrientation() == IFXTQTTriangle::TipUp)
            uDirectionA = pNeighHood->ReOrient (4, IFXTQTAddress::Base);
        else
            uDirectionA = pNeighHood->ReOrient (4, IFXTQTAddress::Right);

        pTriangle->GetSubdivNeighbor (m_pSubdivMgr, uDirectionA, pNeighHood, 8);
    }

    if (pNeighHood->VertexPresent(5))
    {
        pTriangle = pNeighHood->GetTriangle(5);
        if (pTriangle->GetSametOrientation() == IFXTQTTriangle::TipUp)
            uDirectionA = pNeighHood->ReOrient (5, IFXTQTAddress::Right);
        else
            uDirectionA = pNeighHood->ReOrient (5, IFXTQTAddress::Base);

        pTriangle->GetSubdivNeighbor (m_pSubdivMgr, uDirectionA, pNeighHood, 9);
    }
}

void IFXButterflyScheme::SubdivideEdge (IFXAttributeNeighborhood *pNeighHood)
{

    IdentifyLayoutAndApplyMask (pNeighHood->GetPositionMask(),  m_pMask[BFMask3D],       pNeighHood->GetMidpointPosition(), true);
    IdentifyLayoutAndApplyMask (pNeighHood->GetNormalMask(),    m_pMask[BFMask3DNormal], pNeighHood->GetMidpointNormal(),   false);

	 m_pMaskLayout[BFNearBoundaryJustAverage]->SelectMask(
		 pNeighHood->GetTexCoordMask(),
		 m_pMask[BFMask2D],
		 pNeighHood->GetMidpointTexCoord());

}

void IFXButterflyScheme::IdentifyLayoutAndApplyMask(F32 **ppMaskValues, IFXButterflyMask *pMask, F32 *pMidpoint, bool bPosition)
{

    if (ppMaskValues[3] == NULL)
    {

        if (!ppMaskValues[8] || !ppMaskValues[9])
        {

            m_pMaskLayout[BFNearBoundaryJustAverage]->SelectMask(ppMaskValues, pMask, pMidpoint);
        }
        else
        {
            m_pMaskLayout[BFBoundary]->SelectMask(ppMaskValues, pMask, pMidpoint);
        }
    }

    else if (!(ppMaskValues[4] && ppMaskValues[5] && ppMaskValues[6] && ppMaskValues[7]))
    {
        if (bPosition)

            m_pMaskLayout[BFNearBoundaryJustAverage]->SelectMask(ppMaskValues, pMask, pMidpoint);
        else
            m_pMaskLayout[BFNearBoundaryJustAverage]->SelectMask(ppMaskValues, pMask, pMidpoint);
    }
    else
    {

        m_pMaskLayout[BFContinous]->SelectMask(ppMaskValues, pMask, pMidpoint);
    }
}
