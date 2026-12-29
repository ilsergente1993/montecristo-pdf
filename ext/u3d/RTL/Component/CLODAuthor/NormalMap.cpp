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
#include "NormalMap.h"

NormalMap::NormalMap(int n)
{

	hashWidth = (int) (sqrt( (float)n) / 2.0f);
	hashHeight = (int) (hashWidth / 2.0f);

	if ((hashWidth < 5) || (hashHeight < 3))
	{
		hashWidth = 5;
		hashHeight = 3;
	}

	numCells = hashWidth * hashHeight;
	numNormals = n;

	hashTable = new IntList[numCells];
	polarNormals = new PolarCoord[numNormals];
}

NormalMap::~NormalMap()
{

	delete []hashTable;
	delete []polarNormals;
}

void NormalMap::vectorToPolar(IV3D *normal, float *phi, float *theta)
{

	if (normal->z > 1.0f)
	{
		*phi = 0.0f;
	}
	else if (normal->z < -1.0f)
	{
		*phi = 0.0f;
	}
	else
	{
		*phi = acosf(normal->z);
	}

	*theta = atan2f(normal->x, normal->y);
}

void NormalMap::insertNormals (IV3D *normals)
{
	BOOL duplicateNormal;
	U32 index;
	U32 actualNumNormals = numNormals;
	for (unsigned long n = 0; n < numNormals; n++)
	{
		int row, col;
		vectorToPolar (&normals[n], &polarNormals[n].phi, &polarNormals[n].theta);
		polarToRowColumn (polarNormals[n].phi, polarNormals[n].theta, &row, &col);
		int hashIndex = hash (row, col);
		IntList *list = &hashTable[hashIndex];

		duplicateNormal = FALSE;
		if( list->GetFirst() )
			do
			{
				index = list->GetCurrentData();
				if(normals[n].x == normals[index].x &&
					normals[n].y == normals[index].y &&
					normals[n].z == normals[index].z)

					duplicateNormal = TRUE;

			} while (!duplicateNormal && list->GetNext());

		if(!duplicateNormal)
			list->Push(n);
		else
			actualNumNormals--;
	}
}

void NormalMap::nearest (IV3D *normal, unsigned long *index, float *distance)
{
	float phi, theta;
	int row, col;
	vectorToPolar (normal, &phi, &theta);
	polarToRowColumn (phi, theta, &row, &col);

	int left = col - 1;
	int right = col + 1;
	int up = row - 1;
	int down = row + 1;

	float			closestDistance = FLT_MAX;
	float			testDistance;
	unsigned long	closest = 0;
	int				emptyNeighbors = TRUE;
	int r,c;

	for (r = up; r <= down; r++)
	{

		row = r;
		if (row < 0)
			row += hashHeight;
		row = row % hashHeight;

		for (c = left; c <= right; c++)
		{

			col = c;
			if (col < 0)
				col += hashWidth;
			col = col % hashWidth;

			unsigned long hashIndex = hash (row, col);
			IntList *list = &hashTable[hashIndex];

			if (list->GetFirst())
			{
				do
				{
					unsigned long current = list->GetCurrentData();
					PolarCoord *pc = &polarNormals[current];
					testDistance = polarDistanceSquared (phi, theta, pc->phi, pc->theta);

					if (testDistance < closestDistance)
					{
						closestDistance = testDistance;
						closest = current;
						emptyNeighbors = FALSE;
					}
				} while(list->GetNext());
			}

		}
	}

	if (!emptyNeighbors)
	{
		*index = closest;
		*distance = closestDistance;
		return;
	}

	for (unsigned long n = 0; n < numNormals; n++)
	{
		PolarCoord *pc = &polarNormals[n];
		testDistance = polarDistanceSquared (phi, theta, pc->phi, pc->theta);

		if (testDistance < closestDistance)
		{
			closestDistance = testDistance;
			closest = n;
		}
	}

	*index = closest;
	*distance = closestDistance;
}

void NormalMap::searchCell( float phi, float theta, int row, int col,
						    float* closestDistance, unsigned long* closestIndex )
{
	float testDistance;

	if (row < 0) row += hashHeight;
	row = row % hashHeight;
	if (col < 0) col += hashWidth;
	col = col % hashWidth;

	unsigned long hashIndex = hash (row, col);
	IntList *list = &hashTable[hashIndex];

	if (list->GetFirst())
	{
		do
		{
			unsigned long current = list->GetCurrentData();
			PolarCoord *pc = &polarNormals[current];
			testDistance = polarDistanceSquared (phi, theta, pc->phi, pc->theta);

			if (testDistance < *closestDistance)
			{
				*closestDistance = testDistance;
				*closestIndex = current;
			}
		} while(list->GetNext());
	}
}

unsigned long NormalMap::hash (IV3D *normal)
{
	float phi, theta;
	int	row, col;

	vectorToPolar (normal, &phi, &theta);
	polarToRowColumn (phi, theta, &row, &col);
	unsigned long index = hash(row, col);

	return index;
}
