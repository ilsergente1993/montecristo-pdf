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
// IFXDirectX8.h
#ifndef IFX_DIRECTX8_H
#define IFX_DIRECTX8_H

#include "IFXUnknown.h"

#ifdef WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef DIRECT3D_VERSION
#define DIRECT3D_VERSION         0x0800
#endif

#include <windows.h>

#include "d3d8.h"

typedef LPDIRECT3D8 (WINAPI * PFNDirect3DCreate8)(UINT);

IFXDEFINE_GUID(IID_IFXDirectX8,
0x896a7ecf, 0xc918, 0x4039, 0x82, 0x2, 0x8a, 0xaf, 0xc1, 0x9d, 0x18, 0x4f);

class IFXDirectX8 : virtual public IFXUnknown
{
public:

  PFNDirect3DCreate8 Direct3DCreate8;

  virtual IFXRESULT IFXAPI LoadDX8()=0;
protected:
  IFXDirectX8() {Direct3DCreate8 = 0;}
  virtual ~IFXDirectX8() {}
};

typedef IFXSmartPtr<IFXDirectX8> IFXDirectX8Ptr;

#endif

#endif
