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

#ifndef __IFXOBSERVER_H__
#define __IFXOBSERVER_H__

#include "IFXUnknown.h"
class IFXSubject;

IFXDEFINE_GUID(IID_IFXObserver,
0x985328c, 0xed0e, 0x473e, 0xb9, 0x11, 0x23, 0x4f, 0xd2, 0xae, 0xc1, 0xa7);

class IFXObserver : virtual public IFXUnknown

{
public:
	virtual IFXRESULT IFXAPI  Update(IFXSubject* pInSubject, U32 uInChangeBits, IFXREFIID rIType=IID_IFXUnknown)=0;

};

struct SIFXObserverRequest
{
	IFXObserver * pObserver;
	U32	uObserverInterests;
	IFXREFIID rInterfaceType;
	U32 shift;
	U32 timeStamp;
	SIFXObserverRequest( IFXObserver* pObs,
	                     U32           interests,
						 IFXREFIID rIType,
						 U32 shiftBits=0,
						 U32 ts = (U32)-1 ): pObserver(pObs),
	                                      uObserverInterests(interests),
										  rInterfaceType(rIType),shift(shiftBits),timeStamp(ts){};
};

#endif
