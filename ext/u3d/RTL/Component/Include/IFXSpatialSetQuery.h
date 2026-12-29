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

#ifndef __IFXSPATIALSETQUERY_H__
#define __IFXSPATIALSETQUERY_H__

#include "IFXUnknown.h"
class IFXFrustum;
class IFXCollection;

IFXDEFINE_GUID(IID_IFXSpatialSetQuery,
0x5b00d081, 0x4078, 0x496c, 0x96, 0x7d, 0xcc, 0xe1, 0x8a, 0xa1, 0xa5, 0x5f);

class IFXSpatialSetQuery : virtual public IFXUnknown

{
public:

	virtual IFXRESULT IFXAPI QueryForSpatialSet(
			 const IFXFrustum*	pFrustum,
			 SPATIALINSTANCE_LIST*&		rpOpaque,
			 SPATIALINSTANCE_LIST*&		rpTranslucent,
			 F32&				ruOutNearClipPlane,
			 F32&				ruOutFarClipPlane )=0;

	virtual const IFXCID& IFXAPI GetCollectionCID() const=0;

	virtual IFXRESULT IFXAPI SetCollection( IFXCollection* pInCollection )=0;

	virtual IFXRESULT IFXAPI GetCollection( IFXCollection*& rpOutCollection ) const =0;

};

#endif
