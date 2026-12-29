//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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

#ifndef __IFXSUBDIVMODIFIER_H__
#define __IFXSUBDIVMODIFIER_H__

#include "IFXUnknown.h"
#include "IFXModifier.h"

IFXDEFINE_GUID(IID_IFXSubdivModifier,
0xb37553b7, 0x1c5e, 0x11d4, 0x94, 0xdc, 0x0, 0xa0, 0xc9, 0xa0, 0xfb, 0xae);

class IFXSubdivModifier : virtual public IFXModifier
{
public:

    virtual IFXRESULT IFXAPI  GetEnable     (BOOL* pbEnable)   = 0;

     virtual IFXRESULT IFXAPI  SetEnable     (BOOL  bEnable)    = 0;

    virtual IFXRESULT IFXAPI  GetDepth      (U32*  pDepth)     = 0;

 	virtual IFXRESULT IFXAPI  SetDepth      (U32   depth)      = 0;

    virtual IFXRESULT IFXAPI  GetTension    (F32*  pTension)   = 0;

	virtual IFXRESULT IFXAPI  SetTension    (F32   tension)    = 0;

	virtual IFXRESULT IFXAPI  GetError      (F32*  pError)     = 0;

	virtual IFXRESULT IFXAPI  SetError      (F32   error)      = 0;

    virtual IFXRESULT IFXAPI  GetAdaptive   (BOOL* pbAdaptive) = 0;

     virtual IFXRESULT IFXAPI  SetAdaptive   (BOOL  bAdaptive)  = 0;
};

#endif
