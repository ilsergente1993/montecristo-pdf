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
#include <math.h>
#include <float.h>
#include "PairFinder.h"
#define VTXIDX(x) ((x) - vertices)

PairFinder::PairFinder(VertexPairContractor *v, CLODGenerator::Params *pParams)
{
	progressCallback = pParams->progressCallback;
	progressFrequency = pParams->progressFrequency;
	vpc = v;
	thresh = pParams->mergeThresh;
	within = pParams->mergeWithin;
	stack = NULL;
	vtags = NULL;

	if(thresh < (FLT_EPSILON * 1000))
		thresh = FLT_EPSILON * 1000;

	binsize = thresh;
	threshSquared = thresh * thresh;
	newPairs = 0;
	vertices = vpc->getVertices();
	numVerts = vpc->getNumVerts();
	if(numVerts < 1) return;
	computeBoundingBox();
	xtrans = 0.0f - minx;
	ytrans = 0.0f - miny;
	ztrans = 0.0f - minz;
	if(!within)
	{
		initStack();
		initVtags();
	}

	initHashTable();
	insertVertices();
}

void PairFinder::initVtags()
{
  	vtags = new int[numVerts];

	int i;
	for(i=0;i<numVerts;i++)
			vtags[i] = 0;
	int id = 1;
	for(i = 0; i<numVerts; i++)
	{
		if(vtags[i] == 0)
		{
			tagConnectedVertices(i, id);
			id++;
		}
	}
}

void PairFinder::tagConnectedVertices(int index, int idtag)
{
	int count, newIndex;
	resetStack();
	do
	{
		vtags[index] = idtag;
		newIndex = index;

		count = getNeighbor(&newIndex);

		while( (count < 1)  &&  (sizeStack() != 0) )
		{
			index = popStack();
			newIndex = index;
			count = getNeighbor(&newIndex);
		}
		if (count > 1)
			pushStack(index);

		index = newIndex;

	} while(count > 0);
}

int PairFinder::getNeighbor(int *index)
{
	Vertex *v = vertices + *index;
	SmallPtrSet *ps = v->GetPairSet();

	U32 SetCtx = 0;
	Pair* p = (Pair*)ps->Begin(SetCtx);
	int notTaggedCount = 0;
	while(notTaggedCount < 2  &&  p)
	{
		int neighborIndex = VTXIDX(p->otherVertex(v));
		if (vtags[neighborIndex] == 0)
		{
			*index = neighborIndex;
			notTaggedCount++;
		}
		p = (Pair*)ps->Next(SetCtx);
	}
	return notTaggedCount;
}

void PairFinder::initHashTable()
{
	float dx = maxx - minx;
	float dy = maxy - miny;
	float dz = maxz - minz;

	double xbinsd = ceil((double) dx / (double) binsize);
	double ybinsd = ceil((double) dy / (double) binsize);
	double zbinsd = ceil((double) dz / (double) binsize);

	if(xbinsd < 1.0) xbinsd = 1.0;
	if(ybinsd < 1.0) ybinsd = 1.0;
	if(zbinsd < 1.0) zbinsd = 1.0;

	double numbins = xbinsd * ybinsd * zbinsd;
	if(numbins > numVerts)
	{
		 double bins2verts = numbins / numVerts;
		 double tileFactor;
		 if((zbinsd > 1.0) & (ybinsd > 1.0) & (xbinsd > 1.0))
			tileFactor = floor( pow(bins2verts, (1.0/3.0)) );
		 else
			tileFactor = floor( pow(bins2verts, (1.0/2.0)) );

		 xbins = (int)ceil( xbinsd / tileFactor);
		 ybins = (int)ceil( ybinsd / tileFactor);
		 zbins = (int)ceil( zbinsd / tileFactor);
	}
	else
	{
		xbins = (int)xbinsd;
		ybins = (int)ybinsd;
		zbins = (int)zbinsd;
	}
	if(xbins<1) xbins=1;
	if(ybins<1) ybins=1;
	if(zbins<1) zbins=1;

	yzbins = zbins*ybins;
	zsize = (float)zbins;
	yzsize = (float)(ybins * zbins);

	tableEntries = xbins*ybins*zbins;
	hashTable = new VertexList*[tableEntries];
	int i;
	for( i=0; i<tableEntries; i++)
		hashTable[i] = NULL;
}

PairFinder::~PairFinder()
{
	delete hashTable;
	delete listElements;
	if(stack) delete stack;
	if(vtags) delete vtags;
}

BOOL PairFinder::findPairs()
{

	int x;
	int y;
	int z;
	for( x=0; x<xbins; x++)
		for( y=0; y<ybins; y++)
			for( z=0; z<zbins; z++) {
				if(vpc->getKill())
					return FALSE;
				if(within)
					findPairsAt(x,y,z);
				else
					findConnectingPairsAt(x,y,z);

			}
	return TRUE;
}

int PairFinder::hash(int x, int y, int z)
{
	x += xbins;
	y += ybins;
	z += zbins;
	float fx = float(x % xbins);
	float fy = float(y % ybins);
	float fz = float(z % zbins);
	float rval = (fx * yzsize + fy * zsize + fz);
	return (int) rval;
}

int PairFinder::hash(float x, float y , float z)
{
	x += xtrans;
	y += ytrans;
	z += ztrans;

	int ix = (int)floorf( x/binsize );
	int iy = (int)floorf( y/binsize );
	int iz = (int)floorf( z/binsize );
	ix = ix % xbins;
	iy = iy % ybins;
	iz = iz % zbins;
	float slot = float(ix * yzbins + iy * zbins + iz);

	return (int) slot;
}

void PairFinder::findPairsAt(int xs, int ys, int zs)
{
	int ci = hash(xs,ys,zs);
	VertexList *v1start = hashTable[ci];
	if(v1start == NULL)
		return;

	int x;
	int y;
	int z;
	for( x = xs-1; x <= xs+1; x++)
	{
		for( y = ys-1; y <= ys+1; y++)
		{
			for( z = zs-1; z <= zs+1; z++)
			{
				int i = hash(x,y,z);
				VertexList *v2 = hashTable[i];
				while(v2 != NULL)
				{
					VertexList *v1 = v1start;
					do
					{
						if(v1->pVert != v2->pVert)
						{
							if(distanceSquared((IV3D*)&(v1->pVert->v), (IV3D*)&(v2->pVert->v)) <= threshSquared)
							{
								vpc->AddPair(v1->pVert, v2->pVert);
								newPairs++;
								if (progressCallback && !(newPairs % progressFrequency))
								{
									(*progressCallback)(newPairs, m_pUserData);
									if(vpc->getKill()) return;
								}
							}
						}
						v1 = v1->pNext;
					} while(v1 != NULL);
					v2 = v2->pNext;
				}
			}
		}
	}
}

void PairFinder::findConnectingPairsAt(int xs, int ys, int zs)
{
	int ci = hash(xs,ys,zs);
	VertexList *v1start = hashTable[ci];
	if(v1start == NULL)
		return;

	int x;
	int y;
	int z;
	for( x = xs-1; x <= xs+1; x++)
	{
		for( y = ys-1; y <= ys+1; y++)
		{
			for( z = zs-1; z <= zs+1; z++)
			{
				int i = hash(x,y,z);
				VertexList *v2 = hashTable[i];
				while(v2 != NULL)
				{
					VertexList *v1 = v1start;
					do
					{
						if( (vtags[VTXIDX(v1->pVert)] != vtags[VTXIDX(v2->pVert)]) && (v1->pVert != v2->pVert))
						{
							if(distanceSquared((IV3D*)&(v1->pVert->v), (IV3D*)&(v2->pVert->v)) <= threshSquared)
							{
								vpc->AddPair(v1->pVert, v2->pVert);
								newPairs++;
								if (progressCallback && !(newPairs % progressFrequency))
								{
									(*progressCallback)(newPairs, m_pUserData);
									if(vpc->getKill()) return;
								}
							}
						}
						v1 = v1->pNext;
					} while(v1 != NULL);
					v2 = v2->pNext;
				}
			}
		}
	}
}

void PairFinder::insertVertices()
{
	VertexList *verts = new VertexList[numVerts];
	listElements = verts;

	int i;
	for( i=0; i<numVerts; i++)
	{
	  int index = hash(vertices[i].v.X(), vertices[i].v.Y(), vertices[i].v.Z());

	  verts[i].pVert = vertices +i;
	  verts[i].pNext = hashTable[index];
	  hashTable[index] = &(verts[i]);
	}
}

void PairFinder::computeBoundingBox()
{
	Vertex *pv = vertices;

	minx = maxx = pv[0].v.X();
	miny = maxy = pv[0].v.Y();
	minz = maxz = pv[0].v.Z();

	int i;
	for( i = 0; i < numVerts; i++)
	{
		if(pv[i].v.X() < minx) minx = pv[i].v.X();
		if(pv[i].v.X() > maxx) maxx = pv[i].v.X();
		if(pv[i].v.Y() < miny) miny = pv[i].v.Y();
		if(pv[i].v.Y() > maxy) maxy = pv[i].v.Y();
		if(pv[i].v.Z() < minz) minz = pv[i].v.Z();
		if(pv[i].v.Z() > maxz) maxz = pv[i].v.Z();
	}
}
