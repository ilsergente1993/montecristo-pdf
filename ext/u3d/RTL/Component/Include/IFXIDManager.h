//***************************************************************************
//
//  Copyright (c) 2001 - 2006 Intel Corporation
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
// IFXIDManager.h
#ifndef IFX_IDMANAGER_H
#define IFX_IDMANAGER_H

#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXIDManager,
0x3240f1e7, 0x3756, 0x47f1, 0xa2, 0xc2, 0x11, 0xb1, 0xb8, 0xfb, 0x13, 0xf5);

class IFXIDManager : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Clear()=0;

	virtual IFXRESULT IFXAPI GetId(U32& uOutId)=0;

	virtual IFXRESULT IFXAPI ReleaseId(U32 uInId)=0;

	virtual void IFXAPI OutputAllocatedIds()=0;

};
typedef IFXSmartPtr<IFXIDManager> IFXIDManagerPtr;

#endif
