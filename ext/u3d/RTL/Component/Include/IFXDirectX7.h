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
// IFXDirectX7.h
#ifndef IFX_DIRECTX7_H
#define IFX_DIRECTX7_H

#include "IFXUnknown.h"

#ifdef WIN32

#ifndef DIRECT3D_VERSION
#define DIRECT3D_VERSION 0x700
#endif

#ifndef DIRECTDRAW_VERSION
#define DIRECTDRAW_VERSION 0x0700
#endif

#ifndef D3D_OVERLOADS
#define D3D_OVERLOADS
#endif

#include "ddraw.h"
#include "d3d.h"

#if (DIRECT3D_VERSION < 0x0800)

#include "DX7asDX8.h"
#endif

typedef HRESULT(WINAPI * PFNDirectDrawEnumerateEx)(LPDDENUMCALLBACKEX pCallBack, LPVOID pvData, DWORD dwFlags);

typedef HRESULT (WINAPI * PFNDirectDrawCreateEx)( GUID*, LPVOID*, REFIID, IUnknown* );

IFXDEFINE_GUID(IID_IFXDirectX7,
0x29442a44, 0xf01e, 0x4241, 0x9c, 0x76, 0xa8, 0x31, 0x37, 0xa8, 0xaf, 0x3f);

class IFXDirectX7 : virtual public IFXUnknown
{
public:

  PFNDirectDrawEnumerateEx m_DirectDrawEnumerateEx;

  PFNDirectDrawCreateEx m_DirectDrawCreateEx;

  virtual IFXRESULT IFXAPI LoadDX7()=0;
protected:
  IFXDirectX7()
  {
    m_DirectDrawEnumerateEx = 0;
    m_DirectDrawCreateEx = 0;
  }
  virtual ~IFXDirectX7() {}
};

typedef IFXSmartPtr<IFXDirectX7> IFXDirectX7Ptr;

#endif

#endif
