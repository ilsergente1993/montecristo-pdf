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

#ifndef __IFXViewResource_H__
#define __IFXViewResource_H__

#include "IFXRenderPass.h"
#include "IFXModel.h"
#include "IFXSpatialSetQuery.h"
#include "IFXMarkerX.h"
#include "IFXRenderContext.h"

class IFXViewLayer;

IFXDEFINE_GUID(IID_IFXViewResource,
0x3d6515ef, 0x13e1, 0x46fb, 0xad, 0xca, 0x53, 0xd5, 0xf1, 0x8d, 0x64, 0xff);

class CIFXViewLayer;

class IFXViewResource : virtual public IFXMarkerX
{
public:

  virtual IFXRESULT IFXAPI  GetRootNode(U32* pNodeIndex, U32* pNodeInstance)=0;

  virtual IFXRESULT IFXAPI  SetRootNode(U32 nodeIndex, U32 nodeInstance)=0;

  virtual void IFXAPI ClearRootNode() = 0;

  virtual IFXRenderClear& IFXAPI GetRenderClear()=0;

  virtual IFXRESULT IFXAPI  GetFogEnableValue( BOOL* pbEnable )=0;

  virtual IFXRESULT IFXAPI  FogEnable( BOOL bEnable )=0;

  virtual IFXRenderFog& IFXAPI GetRenderFog()=0;

  virtual IFXRESULT IFXAPI  GetColorBufferEnabled( BOOL& bEnabled )=0;

  virtual IFXRESULT IFXAPI  SetColorBufferEnabled( BOOL  bEnabled )=0;

  virtual IFXRESULT IFXAPI  GetDepthTestEnabled( BOOL& bEnabled )=0;

  virtual IFXRESULT IFXAPI  SetDepthTestEnabled( BOOL  bEnabled )=0;

  virtual IFXRESULT IFXAPI  GetDepthWriteEnabled( BOOL& bEnabled )=0;

  virtual IFXRESULT IFXAPI  SetDepthWriteEnabled( BOOL  bEnabled )=0;

  virtual IFXRESULT IFXAPI  GetDepthFunc(IFXenum& eDepthFunc )=0;

  virtual IFXRESULT IFXAPI  SetDepthFunc(IFXenum  eDepthFunc )=0;

  virtual IFXRESULT IFXAPI  GetStencilEnabled( BOOL& bEnabled )=0;

  virtual IFXRESULT IFXAPI  SetStencilEnabled( BOOL bEnabled )=0;

  virtual IFXRenderStencil& IFXAPI GetRenderStencil()=0;

  virtual IFXRESULT IFXAPI  SetNumRenderPasses(U32 uNumPasses)=0;

  virtual U32 IFXAPI  GetNumRenderPasses(void)=0;

  virtual IFXRESULT IFXAPI  SetCurrentRenderPass(U32 uPassNum)=0;

  virtual U32       IFXAPI  GetCurrentRenderPass()=0;

  virtual IFXRenderPass* IFXAPI GetRenderPass(void)=0;
  virtual IFXRenderPass* IFXAPI GetRenderPass(U32 uIndex)=0;
};

class IFXViewLayer
{
public:
  IFXViewLayer()
    {
      m_fRotation = 0;
      m_vScale.Set(1,1);
      m_iRegX = 0;
      m_iRegY = 0;
      m_iLocX = 0;
      m_iLocY = 0;
      m_fBlend = 1;
      m_uTextureId = 0;
    }

  virtual ~IFXViewLayer()
    {
    }

  IFXVector2  m_vScale;
  F32     m_iLocX;
  F32     m_iLocY;
  I32     m_iRegX;
  I32     m_iRegY;

  F32     m_fRotation;
  F32     m_fBlend;

  U32     m_uTextureId;
};

#endif
