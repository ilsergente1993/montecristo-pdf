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
#ifndef __IFXSPATIALASSOCIATION_H__
#define __IFXSPATIALASSOCIATION_H__

#include "IFXUnknown.h"
#include "IFXSpatial.h"

IFXDEFINE_GUID(IID_IFXSpatialAssociation,
0x2cc72080, 0xe884, 0x492c, 0xb8, 0xcb, 0x82, 0x7c, 0x3c, 0xc5, 0x69, 0x87);

class IFXSpatialAssociation : virtual public IFXUnknown
{
public:

	enum Type
	{
		LIGHTS
	};

	virtual U32 IFXAPI  GetAssociatedSpatialCount(Type eAssociationType = LIGHTS)=0;

	virtual IFXRESULT IFXAPI  GetAssociatedSpatial(U32 uInSpatialIndex,
	                                       IFXSpatial** ppOutSpatial,
	                                       Type eInAssociationType = LIGHTS)=0;

	virtual IFXRESULT IFXAPI  SetAssociatedSpatials(SPATIALINSTANCE_LIST* pInSpatials,
	                                        U32 uInSpatialCount,
	                                        Type eAssociationType = LIGHTS)=0;

	virtual IFXRESULT IFXAPI  AppendAssociatedSpatials(SPATIALINSTANCE_LIST* pInSpatials,
	                                           U32 uInSpatialCount,
	                                           Type eAssociationType = LIGHTS)=0;

};

#endif
