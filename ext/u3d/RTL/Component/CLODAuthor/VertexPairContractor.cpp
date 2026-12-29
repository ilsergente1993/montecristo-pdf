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
#include <float.h>
#include "Pair.h"
#include "VertexPairContractor.h"
#include "ContractionRecorder.h"
#include "PairFinder.h"
#include "CostMap.h"
#include <memory.h>

#define VTXIDX(x) ((x) - m_pVertices)

#define CLOD_FLT_EPSILON	(FLT_EPSILON * 100.0f)

VertexPairContractor::VertexPairContractor()
{
	mesh			= NULL;
	m_pVertices		= NULL;
	m_NumVerts		= 0;
	m_pFaces		= NULL;
	m_NumFaces		= 0;
	recorder		= NULL;
	m_pPairHeap		= NULL;
	m_pPairHash		= NULL;
	vertsRemoved	= 0;
	killMe			= 0;
	m_rejectionCount = 0;
	m_removeCount	= 0;
	m_keptVertex	= NULL;
	baseVerts = NULL;
	m_pParams		= NULL;
	meshDamage		= NULL;
}

VertexPairContractor::~VertexPairContractor()
{
	delete m_pPairHeap;
	m_pPairHeap		= NULL;
	delete m_pPairHash;
	m_pPairHash		= NULL;
	delete[] m_pVertices;
	m_pVertices		= NULL;
	delete[] m_pFaces;
	m_pFaces		= NULL;
	delete recorder;
	recorder		= NULL;
	if(baseVerts)
	{
		delete [] baseVerts;
		baseVerts = NULL;
	}
}

IFXRESULT VertexPairContractor::init(CLODGenerator::Params *p, BOOL& res)
{
	IFXRESULT result = IFX_OK;
	mesh = p->pMesh;
	m_NumVerts		= mesh->GetMaxMeshDesc()->NumPositions;
	m_NumFacesIn    = mesh->GetMaxMeshDesc()->NumFaces;
	m_pVertices		= new Vertex[m_NumVerts];
	m_pPairHash		= new PairHash( m_NumVerts, m_pVertices );
	recorder		= new ContractionRecorder(p);

	U32 i;

	res = TRUE;

	if( !m_pVertices || !m_pPairHash || !recorder )
	{
		if( m_pVertices )
			delete [] m_pVertices;
		if( m_pPairHash )
			delete m_pPairHash;
		if( recorder )
			delete recorder;

		result = IFX_E_OUT_OF_MEMORY;
	}

	if( IFXSUCCESS( result ) )
	{
		m_pParams = p;
		numBaseVerts = p->numBaseVertices;
		if( numBaseVerts > 0 )
		{
			baseVerts = new int[numBaseVerts];
			if( NULL != baseVerts )
				memcpy(baseVerts, p->baseVertices, numBaseVerts*sizeof(int));
			else
				result = IFX_E_OUT_OF_MEMORY;
		}
	}

	if( IFXSUCCESS( result ) )
	{
		normalsMode = p->normalsMode;
		normalsCreaseAngle = p->normalsCreaseAngle;
		meshDamage = p->meshDamage;

		m_pPairHash->Initialize(m_NumFacesIn *2);

		IFXVector3 *pInMeshVerts;
		mesh->GetPositions(&pInMeshVerts);

		for(i = 0; i < m_NumVerts; i++)
		{
			m_pVertices[i].v = pInMeshVerts[i];
		}

		for(i=0; i<numBaseVerts; i++)
		{
			m_pVertices[baseVerts[i]].setBase();
		}

		m_NumFaces = 0;
		m_pFaces = new Face[m_NumFacesIn];

		if( !m_pFaces )
			result = IFX_E_OUT_OF_MEMORY;
	}

	U32 a,b,c;
	Pair *pa, *pb, *pc;

	if( IFXSUCCESS( result ) )
	{
		float area;
		IFXAuthorFace *pFace;
		mesh->GetPositionFaces(&pFace);

		for(i=0; i < m_NumFacesIn; i++)
		{
			a = pFace[i].VertexA();
			b = pFace[i].VertexB();
			c = pFace[i].VertexC();

			if((area = triangleAreaSlow(
				(IV3D*) &m_pVertices[a].v, (IV3D*)&m_pVertices[b].v, (IV3D*)&m_pVertices[c].v)) >
				(CLOD_FLT_EPSILON*CLOD_FLT_EPSILON))
			{
				Face *f;

				pa = m_pPairHash->AddPair(m_pVertices+a, m_pVertices+b);
				pb = m_pPairHash->AddPair(m_pVertices+b, m_pVertices+c);
				pc = m_pPairHash->AddPair(m_pVertices+c, m_pVertices+a);

				f = m_pFaces + m_NumFaces;
				f->Set(pa, pb, pc, i);
				m_NumFaces++;
			}
		}

		if(m_pParams->mergeThresh >= 0.0f)
		{
			PairFinder *pf = new PairFinder(this, m_pParams);

			if( !pf )
			{
				result = IFX_E_OUT_OF_MEMORY;
			}
			else
			{
				pf->findPairs();
				delete pf;
			}
		}
	}

	Pair* pPair;

	if( IFXSUCCESS( result ) )
	{
		if(killMe)
			res = FALSE;
	}

	if( IFXSUCCESS( result ) && res )
	{

		for (i = 0; i < m_NumVerts; i++)
		{
			m_pVertices[i].initBoundary();
			m_pVertices[i].init();
		}

		pPair = m_pPairHash->Begin();

		pPair->setMaxNormalChange(p->maxNormalChange);

		while( pPair )
		{
			pPair->markMaterialBoundaries(mesh);
			pPair = m_pPairHash->Next();
		}

		m_pPairHeap	= new PairHeap(m_pPairHash->Size());
		if( !m_pPairHeap )
			result = IFX_E_OUT_OF_MEMORY;
	}

	if( IFXSUCCESS( result ) && res )
	{
		pPair = m_pPairHash->Begin();
		while(pPair)
		{
			pPair->init();
			pPair->setHeapPosition(m_pPairHeap->Insert(pPair->getCost(), pPair));
			pPair = m_pPairHash->Next();
		}

		recorder->init (m_pParams, m_pVertices, m_pFaces);
	}

	return result;
}

BOOL VertexPairContractor::contractNextPair()
{
	if (!m_pPairHeap->Size())
	{
		FacePtrSet deleted;
		SmallPtrSet adjusted;
		if(m_keptVertex == NULL)
			return FALSE;

		recorder->record(m_keptVertex, m_keptVertex, &deleted, &adjusted);
		m_keptVertex = NULL;
		return FALSE;
	}

	U32 SetCtx = 0;

	Pair *pair = m_pPairHeap->Pop();
	pair->setHeapPosition(0);

	BOOL smallNormalChange;
	if (pair->normalFlips(m_UpdateFaces, m_rvFaces, smallNormalChange)
		&& (m_rejectionCount < m_pPairHeap->Size()))
	{
		pair->setHeapPosition(m_pPairHeap->Insert(pair->getCost(), pair));
		m_rejectionCount++;
		return TRUE;
	}

	m_rejectionCount = 0;

	m_keptVertex = pair->getContractTarget();
	Vertex* removeVertex = pair->otherVertex(m_keptVertex);

	recorder->record(m_keptVertex, removeVertex, pair->GetFaces(), &m_UpdateFaces);

	m_keptVertex->RemovePair(pair);
	removeVertex->RemovePair(pair);
	m_pPairHash->Remove(pair);

	FacePtrSet* pFaceSet = pair->GetFaces();
	Face* pFace = (Face*)pFaceSet->Begin(SetCtx);
	while(pFace)
	{
		pFace->remove();
		pFace = (Face*)pFaceSet->Begin(SetCtx);
	}
	m_pPairHash->DeletePair(pair);

	SmallPtrSet* pRemovePairSet = removeVertex->GetPairSet();
	Pair* rp = (Pair*)pRemovePairSet->Begin(SetCtx);
	Vertex* ov = NULL;

	while(rp)
	{
		ov = rp->otherVertex(removeVertex);
		Pair* existPair = m_pPairHash->Find(m_keptVertex, ov);
		if(existPair)
		{
			existPair->Merge(rp);
			ov->RemovePair(rp);
			m_pPairHeap->Remove(rp->getHeapPosition());
			m_pPairHash->Delete(rp);
		}
		else
		{
			m_pPairHash->Remove(rp);
			rp->ReplaceVertex(removeVertex, m_keptVertex);
			m_pPairHash->Insert(rp);

		}
		rp = (Pair*)pRemovePairSet->Next(SetCtx);
	}
	pRemovePairSet->Clear();

	recorder->recordAttribChanges(m_keptVertex, &m_UpdateFaces, smallNormalChange);

	vertsRemoved++;
	if(m_keptVertex->getNumPairs() == 0)
	{

		FacePtrSet deleted;
		SmallPtrSet adjusted;

		recorder->record(m_keptVertex, m_keptVertex, &deleted, &adjusted);
		m_keptVertex = NULL;
	}
	else
	{

		m_keptVertex->updatePairCosts (removeVertex);

		SmallPtrSet* kvPairs = m_keptVertex->GetPairSet();
		rp = (Pair*) kvPairs->Begin(SetCtx);
		while(rp)
		{

			if( rp->NumFaces() == 0 )
			{

				if( !rp->getv1()->getBase() && ! rp->getv1()->HasFaces())
				{
					rp->setContractTarget(2);
					rp->setCost(0.0);
				}
				else
				{
					if( !rp->getv2()->getBase() &&  ! rp->getv2()->HasFaces() )
					{
						rp->setContractTarget(1);
						rp->setCost(0.0);
					}
				}
			}
			m_pPairHeap->Reinsert(rp->getHeapPosition(), rp->getCost());
			rp = (Pair*) kvPairs->Next(SetCtx);
		}

	}

	if (m_pParams->progressCallback && !(m_removeCount % m_pParams->progressFrequency))
	{
		(*m_pParams->progressCallback)(m_pPairHeap->Size(), m_pParams->pProgressCallBackUserData);
		m_removeCount = 0;

		if(killMe == TRUE)
			return FALSE;
	}
	m_removeCount++;

	return TRUE;
}

BOOL VertexPairContractor::contractAll( IFXProgressCallback *pPCB )
{

    U32 uSize = m_pPairHeap->Size();
    F32 fStep = (F32)( uSize / 100.0f );
    F32 fSum = 0.0f;
    U32 uCount = 0;
    if( pPCB )
    {
        pPCB->InitializeProgress( 100.0f );
    }

	while(contractNextPair())
	{
        uCount++;
        if( pPCB && uCount > (U32)fSum )
        {
            fSum += fStep;
            if( fSum/fStep < 100.0f )
                pPCB->UpdateProgress( fSum/fStep );
            fStep = (F32)( m_pPairHeap->Size() / 100.0f );
        }
    };

	if(killMe)
		return FALSE;

	recorder->reOrderIndices();

	return TRUE;
}
