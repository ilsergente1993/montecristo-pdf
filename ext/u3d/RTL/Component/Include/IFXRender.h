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
// IFXRender interface class
#ifndef IFX_RENDER_H
#define IFX_RENDER_H

#include "IFXRenderContext.h"

IFXDEFINE_GUID(IID_IFXRender,
			   0xcf0d9fbd, 0xaa95, 0x42ee, 0x9f, 0x46, 0xa2, 0x15, 0x8d, 0x4, 0x32, 0x6e);

class IFXRender : virtual public IFXRenderContext
{
public:
	using IFXRenderContext::Initialize;

	virtual IFXRESULT IFXAPI Initialize(U32 uDeviceNum)=0;

	virtual IFXRESULT IFXAPI MakeCurrent()=0;

	virtual IFXRESULT IFXAPI SetWindow(IFXRenderWindow& rWindow)=0;
};

typedef IFXSmartPtr<IFXRender> IFXRenderPtr;

#endif
