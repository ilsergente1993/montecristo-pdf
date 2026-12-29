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

#ifndef IFXUnknown_H
#define IFXUnknown_H

#if defined (_MSC_VER)
#pragma warning (disable : 4250)
#endif

#include "IFXDataTypes.h"
#include "IFXResult.h"
#include "IFXGUID.h"
#include "IFXSmartPtr.h"

class IFXUnknown
{
  public:
    virtual ~IFXUnknown() {}

    virtual U32 IFXAPI  AddRef( void ) = 0;

    virtual U32 IFXAPI  Release( void ) = 0;

    virtual IFXRESULT IFXAPI  QueryInterface( IFXREFIID interfaceId,
                      void**  ppInterface ) = 0;
};

IFXDEFINE_GUID(IID_IFXUnknown,
    0xDEC1B7A0, 0x3DC7, 0x11d3, 0x81, 0xF4, 0x00, 0x04, 0xAC, 0x2E, 0xDB, 0xCD );

typedef IFXSmartPtr<IFXUnknown> IFXUnknownPtr;

#endif
