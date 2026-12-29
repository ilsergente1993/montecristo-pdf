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
//	CIFXBoundFace.cpp
//
//	DESCRIPTION
//
//		Source file for CIFXBoundFace class.  Contains definitions for the
//		methods that manipulate a bounding face.
//
//	NOTES
//
//*****************************************************************************
//*****************************************************************************
//	Includes
//*****************************************************************************
#include "CIFXBoundFace.h"

CIFXBoundFace::CIFXBoundFace()
{
}

CIFXBoundFace::~CIFXBoundFace()
{
}

void CIFXBoundFace::GetCentroid(IFXVector3& vCentroid)
{
	vCentroid = m_vCentroid;
}

F32 CIFXBoundFace::GetCentroidComponent(U32 uIndex)
{
	IFXASSERT(uIndex <= 2);

	return m_vCentroid[uIndex];
}

void CIFXBoundFace::SetCentroid(IFXVector3& vCentroid)
{
	m_vCentroid = vCentroid;
}

IFXRESULT CIFXBoundFace::GetFace(IFXU32Face *pFace)
{
	IFXRESULT result = IFX_OK;

	if( pFace )
		*pFace = m_face;
	else
		result = IFX_E_INVALID_POINTER;
	return result;
}

IFXRESULT CIFXBoundFace::SetFace(IFXU32Face *pFace)
{
	IFXRESULT result = IFX_OK;

	if( pFace )
		m_face = *pFace;
	else
		result = IFX_E_INVALID_POINTER;
	return result;
}

U32 CIFXBoundFace::GetMeshID()
{
	return m_uMeshID;
}

void CIFXBoundFace::SetMeshID(U32 uMeshID)
{
	m_uMeshID = uMeshID;
}

U32 CIFXBoundFace::GetFaceID()
{
	return m_uFaceID;
}

void CIFXBoundFace::SetFaceID(U32 uFaceID)
{
	m_uFaceID = uFaceID;
}

BOOL CIFXBoundFace::GetIntersect()
{
	return m_bIntersect;
}

void CIFXBoundFace::SetIntersect(BOOL bFlag)
{
	m_bIntersect = bFlag;
}
