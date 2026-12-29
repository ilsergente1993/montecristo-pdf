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

#ifndef IFXCLODMODIFIER_H
#define IFXCLODMODIFIER_H

#include "IFXUnknown.h"
#include "IFXModifier.h"

IFXDEFINE_GUID(IID_IFXCLODModifier,
0xcee2be13, 0x466d, 0x426e, 0x91, 0xa3, 0xd6, 0xcc, 0x79, 0x49, 0x21, 0xf8);

class IFXCLODModifier : virtual public IFXModifier
{
public:

	virtual IFXRESULT IFXAPI  GetCLODScreenSpaceControllerState(BOOL* pbOutOn)=0;

	virtual IFXRESULT IFXAPI  SetCLODScreenSpaceControllerState(BOOL bInOn)=0;

	virtual IFXRESULT IFXAPI  GetLODBias(F32* pfOutCLODScreenSpaceBias)=0;

	virtual IFXRESULT IFXAPI  SetLODBias(F32 fInCLODScreenSpaceBias)=0;

	virtual IFXRESULT IFXAPI  GetCLODLevel(F32* pfOutCLODLevel)=0;

	virtual IFXRESULT IFXAPI  SetCLODLevel(F32 fInCLODLevel)=0;
};

#endif
