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
#include "Primitives.h"

void computePlaneEquation (IV3D *v1, IV3D *v2, IV3D *v3, float *A, float *B, float *C, float *D)
{

	IV3D tV1, tV2;
	subtract3D (v3, v1, &tV1);
	subtract3D (v3, v2, &tV2);

	IV3D vCross;
	crossprod (&tV1, &tV2, &vCross);
	normalize3D (&vCross);

	float d = - (vCross.x * v1->x) - (vCross.y * v1->y) - (vCross.z * v1->z);

	*A = vCross.x;
	*B = vCross.y;
	*C = vCross.z;
	*D = d;
}

inline float vectorlen(IV3D* v)
{
	return (float ) sqrt(v->x*v->x + v->y*v->y + v->z*v->z);
}

#ifdef cl
#pragma optimize( "", off )
#endif

float triangleAreaSlow (IV3D *v1, IV3D *v2, IV3D *v3)
{
	IV3D tV1, tV2, tV3;
	IV3D vCross;

	subtract3D (v3, v1, &tV1);
	subtract3D (v3, v2, &tV2);
	subtract3D (v1, v2, &tV3);

	if(tV3.x == 0.0f && tV3.y == 0.0f && tV3.z == 0.0f)
		return 0.0f;
	if(tV2.x == 0.0f && tV2.y == 0.0f && tV2.z == 0.0f)
		return 0.0f;
	if(tV1.x == 0.0f && tV1.y == 0.0f && tV1.z == 0.0f)
		return 0.0f;

	crossprod (&tV1, &tV2, &vCross);
	return 0.5f * vectorlen (&vCross);
}
#ifdef cl
#pragma optimize( "", on )
#endif

float triangleArea (IV3D *v1, IV3D *v2, IV3D *v3)
{
	IV3D tV1, tV2;
	IV3D vCross;

	subtract3D (v3, v1, &tV1);
	subtract3D (v3, v2, &tV2);

	crossprod (&tV1, &tV2, &vCross);

	return 0.5f * vectorlen (&vCross);
}

float tetrahedronVolume (IV3D *v1, IV3D *v2, IV3D *v3, IV3D *v4)
{
	IV3D tV1, tV2, tV3;
	IV3D vCross;

	subtract3D (v4, v1, &tV1);
	subtract3D (v4, v2, &tV2);
	subtract3D (v4, v3, &tV3);

	crossprod (&tV1, &tV2, &vCross);
	float dot = dotProduct3D (&vCross, &tV3);
	float volume = 1.0f / 6.0f * dot;

	return volume;
}
