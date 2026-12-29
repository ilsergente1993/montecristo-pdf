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

#ifndef IFXSTDIO_H__
#define IFXSTDIO_H__

#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXStdio,
0x4ac57844, 0xeb76, 0x11d3, 0x95, 0x19, 0x0, 0xa0, 0xc9, 0xa, 0xb1, 0x36);

class IFXStdio : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Open(const IFXCHAR *pFilename) = 0;

	virtual IFXRESULT IFXAPI  Close() = 0;
};

#endif
