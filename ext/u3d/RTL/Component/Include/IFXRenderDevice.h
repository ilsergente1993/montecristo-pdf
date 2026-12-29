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
// IFXRenderDevice.h

#ifndef IFX_RENDER_DEVICE_H
#define IFX_RENDER_DEVICE_H

#include "IFXRenderCaps.h"

IFXDEFINE_GUID(IID_IFXRenderDevice,
0xadb22ce4, 0x899d, 0x46d1, 0x8c, 0xdf, 0xc3, 0x7b, 0x8d, 0x81, 0x54, 0x3c);

class IFXRenderDevice : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI GetSupported(U32 uDeviceNum, BOOL& bSupported)=0;

	virtual IFXRESULT IFXAPI Initialize(U32 uDeviceNum)=0;

	virtual IFXRESULT IFXAPI DeleteMesh(U32 uInMeshId)=0;

	virtual IFXRESULT IFXAPI DeleteTexture(U32 uInId)=0;

	virtual IFXRESULT IFXAPI GetCaps(IFXRenderCaps& rCaps) const=0;

protected:

	IFXRenderDevice() {}
	virtual ~IFXRenderDevice() {}
};

typedef IFXSmartPtr<IFXRenderDevice> IFXRenderDevicePtr;

#endif
