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

#ifndef __IFXVIEW_H__
#define __IFXVIEW_H__

#include "IFXNode.h"
#include "IFXModel.h"
#include "IFXSpatialSetQuery.h"
#include "IFXViewResource.h"

class IFXViewLayer;

IFXDEFINE_GUID(IID_IFXView,
0x7a29861B, 0x8b01, 0x11d3, 0x84, 0x67, 0x0, 0xa0, 0xc9, 0x39, 0xb1, 0x4);

class IFXView : virtual public IFXNode
{
public:
	virtual IFXViewResource* IFXAPI GetViewResource( void )=0;
	virtual IFXRESULT IFXAPI GetViewResourceID(U32*)=0;
	virtual IFXRESULT IFXAPI SetViewResourceID(U32)=0;

  virtual IFXRESULT IFXAPI RenderView(IFXRenderContext* pRenderContext, U32 ViewInstance = 0)=0;
  virtual IFXRESULT IFXAPI RenderViewLayer(U32 uLayer, IFXRenderContext& rRenderLayer, IFXRect *pViewport, F32 fScaleX, F32 fScaleY)=0;

  virtual F32     IFXAPI GetFarClip()=0;

  virtual IFXRESULT IFXAPI SetFarClip(F32 distance)=0;

  virtual F32     IFXAPI GetNearClip()=0;

  virtual IFXRESULT IFXAPI SetNearClip(F32 distance)=0;

  virtual IFXRESULT IFXAPI GetViewport(IFXF32Rect& rcView)=0;

  virtual IFXRESULT IFXAPI SetViewport(const IFXF32Rect& rcView)=0;

  virtual IFXRESULT IFXAPI GetOrthoHeight(F32* pOrthoHeight)=0;

  virtual IFXRESULT IFXAPI SetOrthoHeight(F32 orthoHeight)=0;

  virtual IFXRESULT IFXAPI GetProjection(F32* pProjectionDegrees)=0;

  virtual IFXRESULT IFXAPI SetProjection(F32 degrees)=0;

  virtual IFXRESULT IFXAPI GetProjection(IFXVector3* pProjVector)=0;

  virtual IFXRESULT IFXAPI SetProjection(IFXVector3 projVector)=0;

  virtual IFXRESULT IFXAPI GetLayerCount(IFXenum uLayer, U32& uLayerCount)=0;

  virtual IFXRESULT IFXAPI InsertLayer(IFXenum uLayer, U32 uIndex,
                  const IFXViewLayer& Layer, IFXRect *pViewport, F32 fScaleX, F32 fScaleY)=0;

  virtual IFXRESULT IFXAPI AddLayer(IFXenum uLayer, const IFXViewLayer& Layer, IFXRect *pViewport, F32 fScaleX, F32 fScaleY)=0;

  virtual IFXRESULT IFXAPI RemoveLayer(IFXenum uLayer, U32 uIndex)=0;

  virtual IFXRESULT IFXAPI GetLayer(IFXenum uLayer, U32 uIndex, IFXViewLayer& Layer)=0;
  virtual CIFXViewLayer* IFXAPI GetLayer(IFXenum uLayer)=0;

  virtual IFXRESULT IFXAPI SetLayer(IFXenum uLayer, U32 uIndex, const IFXViewLayer& Layer, IFXRect *pViewport, F32 fScaleX, F32 fScaleY)=0;
  virtual IFXRESULT IFXAPI RecalcAllLayerMatrices(IFXRect *pViewport, F32 fScaleX, F32 fScaleY)=0;

	using IFXNode::Pick;

  virtual IFXRESULT IFXAPI Pick(F32 x, F32 y, U32 ViewInstance, IFXModel** ppOutPickedModel, U32* pInstance)=0;

  virtual IFXRESULT IFXAPI PickMultiple(F32 x, F32 y, U32 ViewInstance, IFXSimpleList** ppPickedObjectList)=0;

  virtual IFXRESULT IFXAPI SetScale(F32 fScaleX, F32 fScaleY )=0;

  virtual IFXRESULT IFXAPI GetScale(F32& fScaleX, F32& fScaleY ) const=0;

  virtual F32       IFXAPI GetAspect()=0;

  virtual IFXRESULT       IFXAPI SetAspect( F32 a )=0;

  virtual const IFXVector3& IFXAPI ClipPlane( U32 uInClipPlaneId ) const=0;

  virtual IFXRESULT IFXAPI GetCullingSubsystem( IFXSpatialSetQuery*& rpOutCuller )=0;

  virtual IFXRESULT IFXAPI SetCullingSubsystem( IFXSpatialSetQuery& rInCuller )=0;

  virtual F32 IFXAPI GetDistanceToProjectionPlane()=0;

  virtual IFXRESULT IFXAPI WindowToFilm(F32 in_x, F32 in_y,
                        IFXVector3* out_pFilmPt)=0;

  virtual IFXRESULT IFXAPI FrustumToWindow(const IFXVector3* in_pVector,
    I32* const out_pX, I32* const out_pY) const=0;

  virtual void IFXAPI SetAttributes( U32 uAttrib ) = 0;
  virtual U32 IFXAPI GetAttributes( void ) = 0;
};

#endif
