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
#ifndef IFXUPDATES_DOT_H
#define IFXUPDATES_DOT_H

#include "IFXDataTypes.h"
#include "IFXResult.h"

typedef struct
{
	U32 face;
	U32 corner;
	U32 newUp;
	U32 newDown;
} IFXFaceUpdate;

class IFXResolutionChange
{
public:
	IFXResolutionChange() { deltaVerts = 0; deltaFaces = 0; numFaceUpdates = 0; };
	U32 deltaVerts;
	U32 deltaFaces;
	U32 numFaceUpdates;
};

class IFXUpdates
{

public:

	IFXUpdates();

	~IFXUpdates();

	IFXRESULT Allocate(U32 rc, U32 fu);

	U32 numResChanges;
	IFXResolutionChange *pResChanges;

	U32 numFaceUpdates;
	IFXFaceUpdate *pFaceUpdates;
};

IFXINLINE IFXUpdates::IFXUpdates()
{
    numResChanges = 0;
    numFaceUpdates = 0;
    pResChanges = NULL;
    pFaceUpdates = NULL;
}

IFXINLINE IFXUpdates::~IFXUpdates()
{
    if (pFaceUpdates)
    {
        delete[] pFaceUpdates;
        pFaceUpdates = NULL;
    }

    if (pResChanges)
    {
        delete[] pResChanges;
        pResChanges = NULL;
    }
}

IFXINLINE IFXRESULT IFXUpdates::Allocate(U32 rc, U32 fu)
{
	IFXRESULT returnCode = IFX_OK;
    if (pResChanges)
    {
        delete [] pResChanges;
        pResChanges = NULL;
    }
    if (pFaceUpdates)
    {
        delete [] pFaceUpdates;
        pFaceUpdates = NULL;
    }

	pResChanges     = new IFXResolutionChange[rc];
	pFaceUpdates    = new IFXFaceUpdate[fu];

	if(pResChanges && pFaceUpdates)
    {

		numResChanges = rc;
		numFaceUpdates = fu;
	}
	else
	{
		if (pResChanges)
		{
			delete [] pResChanges;
			pResChanges = NULL;
		}
		if (pFaceUpdates)
		{
			delete [] pFaceUpdates;
			pFaceUpdates = NULL;
		}

		returnCode = IFX_E_OUT_OF_MEMORY;
	}
	return returnCode;
}

#endif
