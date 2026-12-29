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
#ifndef PAIR_DOT_H
#define PAIR_DOT_H
#include "Vertex.h"
#include "Primitives.h"
#include "Face.h"
#include "FacePtrSet.h"
#include "SmallPtrSet.h"
#include "QEConstants.h"
#include "IFXAuthorCLODMesh.h"

#define LEN_EPSILON FLT_EPSILON*5.0f

class Pair
{
private:
	UPTR HeapContext;
	static float cosMaxNormalChange;
	BOOL continuousTexCoords(IFXAuthorCLODMesh*);
	BOOL texCoordsEqual(Face *face1, int slot1, Face* face2, int slot2, IFXAuthorCLODMesh*);
	inline BOOL isZero( IV3D *v1 );

protected:
	Vertex *v1,*v2;
	float weight;
	float cost;
	BOOL materialBoundary;

	FacePtrSet m_Faces;

public:
	Pair* m_pHashNext;

	Pair();
	~Pair();

	void Setup(Vertex *vert1, Vertex *vert2);
	void init();

	inline Vertex* getv1()          { return v1; };
	inline Vertex* getv2()          { return v2; };

	inline FacePtrSet* GetFaces()  { return &m_Faces; };
	inline U32 NumFaces()     { return m_Faces.Size(); };

	void AddFaces(FacePtrSet* fs);

	inline void AddFace(Face *face) { m_Faces.Insert(face); };
	inline void RemoveFace(Face *f) { m_Faces.Remove(f); };

	inline float getCost()          { return cost;};
	inline void  setCost(float c) { cost = c; };

	Vertex* getContractTarget();
	void    setContractTarget(int vert);

	void computeCost(Matrix4x4*);

	BOOL normalFlips(SmallPtrSet&, SmallPtrSet&, BOOL& smallNormalChange);

	inline BOOL boundary ()
	{
		if ((m_Faces.Size() == 1) || materialBoundary)
			return TRUE;
		return FALSE;
	};
	inline BOOL isEdge()
	{
		if (m_Faces.Size() > 0)
			return TRUE;
		return FALSE;
	};
	void ReplaceVertex (Vertex *removeVertex, Vertex *keepVertex);

	void markMaterialBoundaries(IFXAuthorCLODMesh*);

	inline UPTR getHeapPosition() { return HeapContext; };
	inline void setHeapPosition (UPTR i) { HeapContext = i; };

	inline Vertex* getCommonVertex(Pair *p)
	{
		if(v1 == p->v1) return v1;
		if(v1 == p->v2) return v1;
		return v2;
	};

	void Merge(Pair *pair);

	inline Vertex* otherVertex(Vertex *v)
	{
		if(v==v1)
			return v2;
		return v1;
	};

	BOOL IsEqual(Vertex* in_v1, Vertex* in_v2)
	{
		IFXASSERT(in_v1<in_v2);
		return v1 == in_v1 && v2 == in_v2;
	};
	void setMaxNormalChange(float f) { cosMaxNormalChange = (float) cos(f*(3.14159/180.0)); };

private:

	Matrix4x4 *m_pQuadric;
public:

	inline Matrix4x4& BoundaryQuadric()
	{
		if (!m_pQuadric)
			computeBoundaryQuadric();
		return (*m_pQuadric);
	};

	void computeQuadric(Matrix4x4*);
	void computeBoundaryQuadric();
	void deleteBoundaryQuadric();
};

#endif
