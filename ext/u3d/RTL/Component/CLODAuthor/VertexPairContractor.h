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
#ifndef VERTEXPAIRCONTRACTOR_DOT_H
#define VERTEXPAIRCONTRACTOR_DOT_H
#include "Primitives.h"
#include "Vertex.h"
#include "Face.h"
#include "Pair.h"
#include "ContractionRecorder.h"
#include "PairHash.h"
#include "IFXFastHeap.h"
#include "CLODGenerator.h"
#include "IFXProgressCallback.h"

typedef IFXFastHeap<float, Pair*> PairHeap;

class VertexPairContractor
{
public:
	int metric2Start;
	int vertsRemoved;

	VertexPairContractor();
	virtual ~VertexPairContractor();

	virtual IFXRESULT IFXAPI  init( CLODGenerator::Params *p, BOOL& res );
	inline U32 size() { return m_pPairHeap->Size(); };

	inline void kill() { killMe = TRUE; };
	inline BOOL getKill() { return killMe; };

	BOOL contractNextPair();
    BOOL contractAll( IFXProgressCallback *pPCB );

	Vertex* getVertices() {  return m_pVertices; };
	int getNumVerts() { return m_NumVerts; };

	void AddPair(Vertex* v1, Vertex* v2)
	{
		m_pPairHash->AddPair(v1, v2);
	};

protected:

	IFXAuthorCLODMesh*		mesh;

	PairHeap*   m_pPairHeap;
	PairHash*	m_pPairHash;

	Vertex*	m_pVertices;
	U32		m_NumVerts;

	Face*	m_pFaces;
	int		m_NumFaces;

private:
	CLODGenerator::Params *m_pParams;
	ContractionRecorder *recorder;

	BOOL  killMe;

	U32	  numBaseVerts;
	int   *baseVerts;
	U32		m_NumFacesIn;

	CLODGenerator::NormalsMode		normalsMode;
	float			normalsCreaseAngle;

	float *meshDamage;
	void findUnconnectedPairs(float withinDistance);

	SmallPtrSet m_UpdateFaces;
	SmallPtrSet m_rvFaces;

	U32 m_rejectionCount;
	Vertex* m_keptVertex;
	int m_removeCount;
};

#endif
