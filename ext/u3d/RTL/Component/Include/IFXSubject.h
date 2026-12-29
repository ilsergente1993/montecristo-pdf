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

#ifndef __IFXSUBJECT_H__
#define __IFXSUBJECT_H__
#include "IFXUnknown.h"
class IFXObserver;

IFXDEFINE_GUID(IID_IFXSubject,
0xa88bfe00, 0xd1e5, 0x4f01, 0xa2, 0x4a, 0x44, 0xbf, 0x8c, 0x46, 0xc6, 0x2f);

class IFXSubject : virtual public IFXUnknown

{
public:
	virtual IFXRESULT IFXAPI  Attach(IFXObserver* pInObserver, U32 uInIntrestBits,
							 IFXREFIID rIType=IID_IFXUnknown, U32 shiftBits =0)=0;

	virtual IFXRESULT IFXAPI  Detach(IFXObserver* pInObserver)=0;

	virtual void IFXAPI  PostChanges(U32 uInChangedBits)=0;

	virtual void IFXAPI  PreDestruct()=0;
};

#endif
