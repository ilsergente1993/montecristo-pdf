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

#ifndef __IFXBOUNDINGSPHEREDATAELEMENT_H__
#define __IFXBOUNDINGSPHEREDATAELEMENT_H__

#include "IFXUnknown.h"
#include "IFXVector4.h"

IFXDEFINE_GUID(IID_IFXBoundSphereDataElement,
0x58851c7a, 0xd427, 0x4344, 0x80, 0xa7, 0xd5, 0x3, 0x82, 0x4e, 0xdb, 0x15);

class IFXBoundSphereDataElement : virtual public IFXUnknown
{
public:

  virtual IFXVector4& IFXAPI Bound( void )    = 0;

  virtual U32& IFXAPI RenderableIndex( void ) = 0;
};

#endif
