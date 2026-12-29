//***************************************************************************
//
//  Copyright (c) 2004 - 2006 Intel Corporation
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

#ifndef IFXTaskCallback_H
#define IFXTaskCallback_H

#include "IFXTask.h"

typedef IFXRESULT	( IFXTaskCallbackFunction )(
						IFXTaskData*	pTaskData );

class IFXTaskCallback : public IFXTask
{
	public:

		virtual	IFXTaskCallbackFunction* IFXAPI	GetFunction() const = 0;

		virtual	void IFXAPI SetFunction(
							IFXTaskCallbackFunction*	pCallbackFunction ) = 0;
};

IFXDEFINE_GUID(IID_IFXTaskCallback,
0xc2375bc3, 0x54e1, 0x4f4c, 0x87, 0xe3, 0x6b, 0x98, 0x3f, 0xba, 0x37, 0x91);

#endif
