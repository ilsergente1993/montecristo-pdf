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
// IFXRenderServices interface class
#ifndef IFX_RENDERSERVICES_H
#define IFX_RENDERSERVICES_H

#include "IFXUnknown.h"
#include "IFXRenderHelpers.h"
#include "IFXEnums.h"

IFXDEFINE_GUID(IID_IFXRenderServices,
0x44969b67, 0x4a5f, 0x4242, 0xb7, 0x75, 0x54, 0x67, 0xf3, 0x2, 0x97, 0x8b);

struct IFXMonitor
{
	IFXRect m_rcScreen;
	U32 m_uDeviceNum;
};

class IFXRenderServices : virtual public IFXUnknown
{
public:

  virtual IFXRESULT IFXAPI RegisterRenderer(  U32 uRenderId,
                        IFXREFCID cidRender,
                        IFXREFCID cidRenderDevice )=0;

  virtual IFXRESULT IFXAPI ResetSupportedInfo()=0;

  virtual IFXRESULT IFXAPI SetNotSupported(U32 uRenderId)=0;

  virtual BOOL    IFXAPI GetSupported(U32 uRenderId)=0;

  virtual BOOL    IFXAPI GetRecommended(U32 uRenderId)=0;

  virtual IFXRESULT IFXAPI SetRecommended(U32 uRenderId, BOOL bRecommended)=0;

  virtual U32     IFXAPI GetRequestedRenderId()=0;

  virtual IFXRESULT IFXAPI SetRequestedRenderId(U32 uRenderId)=0;

  virtual U32     IFXAPI GetSafeRenderId()=0;

  virtual IFXRESULT IFXAPI SetSafeRenderId(U32 uRenderId)=0;

  virtual BOOL    IFXAPI GetDefaultAAEnalbed()=0;

  virtual IFXRESULT IFXAPI SetDefaultAAEnabled(BOOL bEnabled)=0;

  virtual IFXenum   IFXAPI GetDefaultAAMode()=0;

  virtual IFXRESULT IFXAPI SetDefaultAAMode(IFXenum eAAMode)=0;

  virtual IFXRESULT IFXAPI SetTextureRenderFormat(IFXenum eTexFormat)=0;

  virtual IFXRESULT IFXAPI SetPixelAspectRatio(F32 fRatio)=0;

  virtual IFXRESULT IFXAPI SetDepthBufferFormat(IFXenum eDepthFormat)=0;

  virtual IFXRESULT IFXAPI SetVSyncEnabled(BOOL bEnabled)=0;

  virtual IFXenum   IFXAPI GetTextureRenderFormat()=0;

  virtual F32     IFXAPI GetPixelAspectRatio()=0;

  virtual IFXenum   IFXAPI GetDepthBufferFormat()=0;

  virtual BOOL    IFXAPI GetVSyncEnabled()=0;

  virtual U32     IFXAPI GetColorBufferDepth()=0;

  virtual U32     IFXAPI GetNumDevices()=0;

  virtual const IFXMonitor* IFXAPI GetMonitors(U32& uNumMonitors) const=0;

  virtual IFXRESULT IFXAPI DeleteTexture(U32 uTextureId)=0;

  virtual IFXRESULT IFXAPI DeleteStaticMesh(U32 uId)=0;

  virtual IFXRESULT IFXAPI PurgeDevices()=0;
};

typedef IFXSmartPtr<IFXRenderServices> IFXRenderServicesPtr;

#endif
