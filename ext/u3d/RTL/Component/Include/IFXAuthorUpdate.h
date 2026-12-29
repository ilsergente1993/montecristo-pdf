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
//
// IFXAuthorUpdate.h
//
// DESCRIPTION:
//     Declaration of IFXAuthorUpdate interface
//
// NOTES
//
//*****************************************************************************
#ifndef __IFXAuthorUpdate_H__
#define __IFXAuthorUpdate_H__

#include "IFXDataTypes.h"
#include <memory.h>

struct IFXAuthorFaceUpdate
{
	IFXAuthorFaceUpdate();

	enum AttributeType
	{
		Undefined,
		Position,
		Normal,
		Diffuse,
		Specular,
		Tex0
	};

	U32   FaceIndex;
	U32   Corner;
	AttributeType     Attribute;
	U32   IncrValue;

	U32   DecrValue;

};

struct IFXAuthorVertexUpdate
{
	IFXAuthorVertexUpdate();
	~IFXAuthorVertexUpdate();

	void CopyTo(IFXAuthorVertexUpdate*);

	IFXAuthorVertexUpdate& operator = (const IFXAuthorVertexUpdate&);

	U16 NumNewFaces;
	U16 NumNewNormals;
	U16 NumNewDiffuseColors;

	U16 NumNewSpecularColors;

	U16 NumNewTexCoords;

	U16 NumFaceUpdates;

	IFXAuthorFaceUpdate*  pFaceUpdates;

};

IFXINLINE IFXAuthorVertexUpdate::IFXAuthorVertexUpdate()
{
	NumNewFaces = 0;
	NumNewNormals = 0;
	NumNewDiffuseColors = 0;
	NumNewSpecularColors = 0;
	NumNewTexCoords = 0;
	NumFaceUpdates = 0;
	pFaceUpdates = NULL;

}

IFXINLINE IFXAuthorVertexUpdate::~IFXAuthorVertexUpdate()
{
	IFXDELETE_ARRAY(pFaceUpdates);
}

IFXINLINE void IFXAuthorVertexUpdate::CopyTo(IFXAuthorVertexUpdate* in_pVU)
{
	in_pVU->NumNewFaces = NumNewFaces;
	in_pVU->NumNewNormals = NumNewNormals;
	in_pVU->NumNewDiffuseColors = NumNewDiffuseColors;
	in_pVU->NumNewSpecularColors = NumNewSpecularColors;
	in_pVU->NumNewTexCoords = NumNewTexCoords;
	in_pVU->NumFaceUpdates = NumFaceUpdates;
	NumFaceUpdates = 0;
	IFXDELETE_ARRAY(in_pVU->pFaceUpdates)
		in_pVU->pFaceUpdates = pFaceUpdates;
	pFaceUpdates = NULL;
}

IFXINLINE IFXAuthorVertexUpdate& IFXAuthorVertexUpdate::operator = (const IFXAuthorVertexUpdate& in_rhs)
{
	NumNewFaces = in_rhs.NumNewFaces;
	NumNewNormals = in_rhs.NumNewNormals;
	NumNewDiffuseColors = in_rhs.NumNewDiffuseColors;
	NumNewSpecularColors = in_rhs.NumNewSpecularColors;
	NumNewTexCoords = in_rhs.NumNewTexCoords;
	NumFaceUpdates = in_rhs.NumFaceUpdates;

	if(NumFaceUpdates>0)
	{
		IFXDELETE_ARRAY(pFaceUpdates);
		pFaceUpdates = new IFXAuthorFaceUpdate[NumFaceUpdates];

		memcpy(pFaceUpdates, in_rhs.pFaceUpdates, sizeof(IFXAuthorFaceUpdate) * NumFaceUpdates);
	}

	return *this;
}

IFXINLINE IFXAuthorFaceUpdate::IFXAuthorFaceUpdate()
{
	FaceIndex = 0;
	Corner = 0;
	Attribute = Undefined;
	IncrValue = (U32)-1;
	DecrValue = 0;
}

#endif
