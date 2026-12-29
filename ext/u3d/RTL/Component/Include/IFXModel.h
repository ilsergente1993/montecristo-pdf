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

#ifndef __IFXMODEL_H__
#define __IFXMODEL_H__

#include "IFXNode.h"
#include "IFXResourceClient.h"
#include "IFXSpatialAssociation.h"
#include "IFXFrustum.h"
#include "IFXShaderList.h"

IFXDEFINE_GUID(IID_IFXModel,
0x4517c9f5, 0xb31e, 0x11d3, 0x94, 0xb1, 0x0, 0xa0, 0xc9, 0xa0, 0xfb, 0xae);

#define FRONT_FACE_VISIBILITY 0
#define BACK_FACE_VISIBILITY  1

class IFXLightSet;

class IFXModel : virtual public IFXNode,
				 virtual public IFXResourceClient,
				 virtual public IFXSpatialAssociation,
                 virtual public IFXSpatial
{
public:

	virtual BOOL      IFXAPI GetDebug( void )=0;

	virtual void      IFXAPI SetDebug( BOOL bVisible )=0;

	virtual U32       IFXAPI GetVisibility( void )=0;

	virtual void      IFXAPI SetVisibility( U32 uInVisible )=0;

	virtual U32       IFXAPI GetPickable()=0;

	virtual void      IFXAPI SetPickable(U32 uPickable)=0;

	virtual const IFXFrustum& IFXAPI GetFrustum( void ) const=0;

	virtual IFXRESULT IFXAPI SetFrustum( const IFXFrustum& rInFrustum )=0;

	virtual const IFXLightSet& IFXAPI GetLightSet()=0;

	virtual U32       IFXAPI GetViewSize( void )=0;

	virtual IFXRESULT IFXAPI SetViewSize( U32 uInViewSize )=0;

	virtual IFXRESULT IFXAPI SetResourceIndex( U32 uResourceIndex ) = 0;

	virtual IFXRESULT IFXAPI GetSpatialBound(    IFXVector4&        rOutSphere, U32 WorldInstance )=0;
};

#endif
