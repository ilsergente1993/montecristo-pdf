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

#ifndef __IFXFRUSTUM_H__
#define __IFXFRUSTUM_H__

#include "IFXResult.h"
#include "IFXDataTypes.h"
#include "IFXMatrix4x4.h"
#include "IFXRay.h"

#define IFX_EPSILON 1e-6f
#define DEFAULT_CLIP_PLANE_COUNT 6

enum EIFXFrustumMode
{
  IFX_FRUSTUM_PERSPECTIVE_PROJECTION,
  IFX_FRUSTUM_ORTHOGRAPHIC_PROJECTION,
  IFX_FRUSTUM_PROJECTION_FORCE_32BIT = 0xffffffff
};

#define IFX_FRUSTUM_BOTTOM  0x0000
#define IFX_FRUSTUM_TOP   0x0001
#define IFX_FRUSTUM_RIGHT 0x0002
#define IFX_FRUSTUM_LEFT  0x0003
#define IFX_FRUSTUM_FRONT 0x0004
#define IFX_FRUSTUM_BACK  0x0005

class IFXFrustum
{
public:

  IFXFrustum()
  {
    m_uPlaneCount = DEFAULT_CLIP_PLANE_COUNT;
    m_mWorld.Reset();
    m_fFOV = IFX_EPSILON;
    SetPlane(IFX_FRUSTUM_BOTTOM,IFXRay(IFXVector3(0,0,0),  IFXVector3(0,-1,0)));
    SetPlane(IFX_FRUSTUM_TOP,   IFXRay(IFXVector3(0,0,0),  IFXVector3(0,1,0) ));
    SetPlane(IFX_FRUSTUM_RIGHT, IFXRay(IFXVector3(0,0,0),  IFXVector3(1,0,0) ));
    SetPlane(IFX_FRUSTUM_LEFT,  IFXRay(IFXVector3(0,0,0),  IFXVector3(-1,0,0)));
    SetPlane(IFX_FRUSTUM_FRONT, IFXRay(IFXVector3(0,0,-1), IFXVector3(0,0,1) ));
    SetPlane(IFX_FRUSTUM_BACK,  IFXRay(IFXVector3(0,0,-2), IFXVector3(0,0,-1)));
    m_fAspect = 1;
  }

  const IFXRay&       IFXAPI GetPlane( U32 uInPlaneIndex ) const;

  IFXRESULT           IFXAPI SetPlane( U32             uInPlaneIndex,
                                         const IFXRay&  InPlane );

  const IFXMatrix4x4& IFXAPI GetWorldTransform( void ) const;

  IFXRESULT           IFXAPI SetWorldTransform( const IFXMatrix4x4& mTrans );

  F32           IFXAPI GetFOV( void ) const;

  void        IFXAPI SetFOV( const F32 fFOV);

  F32           IFXAPI GetAspect( void ) const;

  void        IFXAPI SetAspect( const F32 fAspect);

  const IFXRay*   IFXAPI GetPlanes() const { return m_FrustumPlanes; };

  U32     IFXAPI GetPlaneCount() const { return m_uPlaneCount; };

  EIFXFrustumMode IFXAPI GetProjectionMode( void ) const;

  IFXFrustum& operator=( const IFXFrustum& vdIn )
  {
    m_mWorld  = vdIn.GetWorldTransform();
    m_fFOV    = vdIn.GetFOV();
    m_fAspect = vdIn.GetAspect();
	U32 i;
    for (i = 0; i< m_uPlaneCount; i++) m_FrustumPlanes[i] = vdIn.GetPlane(i);
    return (*this);
  }

private:

  IFXRay        m_FrustumPlanes[DEFAULT_CLIP_PLANE_COUNT];

  IFXMatrix4x4        m_mWorld;

  F32                 m_fAspect;

  F32                 m_fFOV;

  U32         m_uPlaneCount;
};

IFXINLINE const IFXRay& IFXAPI
IFXFrustum::GetPlane( U32 uInPlaneIndex ) const
{
  return m_FrustumPlanes[uInPlaneIndex];
}

IFXINLINE IFXRESULT IFXAPI
IFXFrustum::SetPlane( U32            uInPlaneIndex,
                      const IFXRay&  InPlane )
{
  if ( uInPlaneIndex < m_uPlaneCount )
  {
    m_FrustumPlanes[uInPlaneIndex] = InPlane;
    return IFX_OK;
  }
  else
    return IFX_E_INVALID_RANGE;
}

IFXINLINE const IFXMatrix4x4& IFXAPI
IFXFrustum::GetWorldTransform( void ) const
{
  return m_mWorld;
}

IFXINLINE IFXRESULT IFXAPI
IFXFrustum::SetWorldTransform( const IFXMatrix4x4& rInWorldTransform )
{
  m_mWorld = rInWorldTransform;
  return IFX_OK;
}

IFXINLINE F32 IFXAPI
IFXFrustum::GetFOV( ) const
{
  return m_fFOV;
}

IFXINLINE void IFXAPI
IFXFrustum::SetFOV( const F32 fFOV )
{
  m_fFOV = fFOV;
}

IFXINLINE F32 IFXAPI
IFXFrustum::GetAspect( ) const
{
  return m_fAspect;
}

IFXINLINE void IFXAPI
IFXFrustum::SetAspect( const F32 fAspect )
{
  m_fAspect = fAspect;
}

IFXINLINE EIFXFrustumMode IFXAPI
IFXFrustum::GetProjectionMode( void ) const
{
  F32 fDP = m_FrustumPlanes[IFX_FRUSTUM_RIGHT].direction.
        DotProduct(m_FrustumPlanes[IFX_FRUSTUM_LEFT].direction);

  if( fabsf(fDP + 1) < IFX_EPSILON )
    return IFX_FRUSTUM_ORTHOGRAPHIC_PROJECTION;
  else
    return IFX_FRUSTUM_PERSPECTIVE_PROJECTION;
}

#endif
