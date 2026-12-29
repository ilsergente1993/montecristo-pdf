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

#ifndef __IFXCOLLECTION_H__
#define __IFXCOLLECTION_H__

#include "IFXUnknown.h"
#include "IFXSpatial.h"

IFXDEFINE_GUID(IID_IFXCollection,
0xe7aec75e, 0x590c, 0x4b30, 0x88, 0x8e, 0xa9, 0x7b, 0x47, 0xd5, 0x9d, 0x80);

class IFXCollection : virtual public IFXUnknown

{
public:
	virtual const IFXGUID& GetCID() = 0;

	virtual IFXRESULT IFXAPI  InitializeCollection(
	                               IFXSpatial**      pInSpatials = NULL,
	                               U32               uInNumberOfSpatials = 0,
								   IFXSpatial::eType eInType =
	                                               IFXSpatial::UNSPECIFIED )=0;
	virtual IFXRESULT IFXAPI  InitializeCollection( IFXCollection * pInCollection )=0;

	virtual IFXRESULT IFXAPI  AddSpatials( IFXSpatial**      pInSpatials,
	                               U32               uInNumberOfSpatials,
								   IFXSpatial::eType eInType =
	                                               IFXSpatial::UNSPECIFIED )=0;

	virtual IFXRESULT IFXAPI  RemoveSpatials(
	                               IFXSpatial**      pInSpatials,
	                               U32               uInNumberOfSpatials,
								   IFXSpatial::eType eInType =
	                                               IFXSpatial::UNSPECIFIED )=0;

	virtual IFXRESULT IFXAPI  GetSpatials( IFXSpatial**&     rpOutSpatials,
	                               U32&              ruOutNumberOfSpatials,
	                               IFXSpatial::eType eInType               )=0;

};

#endif
