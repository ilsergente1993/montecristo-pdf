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

#ifndef __IFXPICKOBJECT_H__
#define __IFXPICKOBJECT_H__

#include "IFXUnknown.h"
#include "IFXVector3.h"
#include "IFXModel.h"

IFXDEFINE_GUID(IID_IFXPickObject,
0x27b05179, 0x95fe, 0x4df7, 0xab, 0xed, 0xe6, 0x70, 0xd7, 0x99, 0x8b, 0x6a);

class IFXPickObject : public IFXUnknown
{
public:

	virtual F32 IFXAPI GetDistance() = 0;

	virtual U32 IFXAPI GetFaceID() = 0;

	virtual void IFXAPI GetIntersectNormal(IFXVector3& vIntersectNormal) = 0;

	virtual void IFXAPI GetIntersectPoint(IFXVector3& vIntersectPoint) = 0;

	virtual U32 IFXAPI GetMeshID() = 0;

	virtual IFXModel* IFXAPI GetModel() = 0;
	virtual U32 IFXAPI GetInstance() = 0;

	virtual F32 IFXAPI GetUCoord() = 0;

	virtual F32 IFXAPI GetVCoord() = 0;

	virtual void IFXAPI GetVertices( IFXVector3& v1,
							  IFXVector3& v2,
							  IFXVector3& v3 ) = 0;

	virtual void IFXAPI SetModel(IFXModel* pModel) = 0;
	virtual void IFXAPI SetInstance(U32 Instance) = 0;

	virtual void IFXAPI SetIDs( U32 uMeshID,
						 U32 uFaceID ) = 0;

	virtual void IFXAPI SetUVTCoords( F32 fU,
							   F32 fV,
							   F32 fDistance ) = 0;

	virtual void IFXAPI SetVertices( IFXVector3& v1,
							  IFXVector3& v2,
							  IFXVector3& v3 ) = 0;
};

#endif
