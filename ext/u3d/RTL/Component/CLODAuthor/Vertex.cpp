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
#include "Vertex.h"
#include "Pair.h"

Vertex::Vertex()
{
	clearBase();
	clearBoundary();
	clearTextureBoundary();
}

void Vertex::initBoundary()
{
	U32 SetCtx = 0;
	Pair* pPair = (Pair*)m_Pairs.Begin(SetCtx);
	while(pPair && pPair->NumFaces() !=1)
	{
		pPair = (Pair*)m_Pairs.Next(SetCtx);
	}
	if(pPair)
		setBoundary();
	else
		clearBoundary();
}

void Vertex::computeFaceSet(SmallPtrSet& faces)
{
	if (m_Pairs.Size() == 0)
		return;

	U32 SetCtx = 0;
	Pair* pPair = (Pair*)m_Pairs.Begin(SetCtx);
	while(pPair)
	{
		SmallPtrSet_Union(pPair->GetFaces(), &faces);
		pPair = (Pair*)m_Pairs.Next(SetCtx);
	}
}

BOOL Vertex::HasFaces()
{
	if (m_Pairs.Size() == 0)
		return FALSE;

	U32 SetCtx = 0;
	Pair* pPair = (Pair*)m_Pairs.Begin(SetCtx);
	while(pPair)
	{
		if(pPair->NumFaces() != 0)
		{
			return TRUE;
		}
		pPair = (Pair*)m_Pairs.Next(SetCtx);
	}
	return FALSE;
}

void Vertex::init()
{
	computeQuadric();
	setMultiplyVectors();
}

void Vertex::updatePairCosts(Vertex *removed)
{

	Vertex* r = removed;
	quadric += r->Quadric();

	U32 SetCtx = 0;
	Pair* pPair = (Pair*)m_Pairs.Begin(SetCtx);
	Matrix4x4 Quadric;
	while(pPair)
	{
		pPair->computeQuadric(&Quadric);
		pPair->computeCost(&Quadric);
		pPair = (Pair*)m_Pairs.Next(SetCtx);
	}
}

void Vertex::setMultiplyVectors()
{
	IV3D t;
	t.x = v.X();
	t.y = v.Y();
	t.z = v.Z();
	v4x1.set(t);
	v1x4.set(t);
}

void Vertex::computeQuadric()
{

	quadric.reset();

	SmallPtrSet faces;
	computeFaceSet (faces);
	if (faces.Size() == 0)
	{
		return;
	}

	U32 SetCtx = 0;
	Face* pFace = (Face*) faces.Begin(SetCtx);
	while(pFace)
	{

		if (!pFace->isCurrent())
		{
			pFace->computeQuadric();
		}
		quadric += pFace->Quadric();
		pFace = (Face*)faces.Next(SetCtx);
	}

	Pair* pPair = (Pair*) m_Pairs.Begin(SetCtx);
	while(pPair)
	{

		if (pPair->boundary())
		{
			quadric += pPair->BoundaryQuadric();
		}
		pPair = (Pair*) m_Pairs.Next(SetCtx);
	}

}
