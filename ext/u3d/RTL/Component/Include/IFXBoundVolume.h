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

#ifndef IFXBOUNDVOLUME_DOT_H
#define IFXBOUNDVOLUME_DOT_H

#define IFXRESULT_BOUNDINGVOLUME     11

#define IFX_BV_SPLIT_BOTH            MAKE_IFXRESULT_PASS( IFXRESULT_BOUNDINGVOLUME, 0x0001 )
#define IFX_BV_SPLIT_RIGHT           MAKE_IFXRESULT_PASS( IFXRESULT_BOUNDINGVOLUME, 0x0002 )
#define IFX_BV_SPLIT_LEFT            MAKE_IFXRESULT_PASS( IFXRESULT_BOUNDINGVOLUME, 0x0003 )
#define IFX_BV_SPLIT_NONE            MAKE_IFXRESULT_PASS( IFXRESULT_BOUNDINGVOLUME, 0x0004 )
#define IFX_BV_SINGLE_TRI            MAKE_IFXRESULT_PASS( IFXRESULT_BOUNDINGVOLUME, 0x0005 )
#define IFX_BV_MULTI_TRI             MAKE_IFXRESULT_PASS( IFXRESULT_BOUNDINGVOLUME, 0x0006 )

#include "IFXVector3.h"

class IFXBoundVolume
{
public:
	virtual ~IFXBoundVolume() {}

	virtual IFXRESULT IFXAPI  IntersectBound(IFXBoundVolume *pBound) = 0;

	virtual IFXRESULT IFXAPI  IntersectBoxSphere(IFXBoundVolume* pBound,
										 F32             fSphereRadiusSquared,
										 IFXVector3&     vSphereCentroid,
										 IFXVector3&     vContactPoint,
										 IFXVector3      vContactNormal[2]) = 0;

	virtual IFXRESULT IFXAPI  IntersectRay( IFXVector3 vOrigin,
							  		IFXVector3 vDirection,
									U32        uPickType) = 0;

	virtual IFXRESULT IFXAPI  IntersectRayTriangle(IFXVector3 vOrigin,
										   IFXVector3 vDirection,
										   U32        uPickType) = 0;

	virtual	IFXRESULT IFXAPI  IntersectTriangle(IFXBoundVolume *pBound) = 0;
};

#endif
