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
// IFXRenderView.h
// DO NOT INCLUDE THIS DIRECTLY!!!!!
// This is included with IFXRender.h
#ifndef IFX_RENDER_VIEW_H
#define IFX_RENDER_VIEW_H

class IFXRenderView
{
public:

	IFXRenderView();
	virtual ~IFXRenderView();

	IFXRESULT IFXAPI SetProjectionMode(IFXenum eMode);

	IFXRESULT IFXAPI SetUseProjectionRect(BOOL bUseProjRect);

	IFXRESULT IFXAPI SetAutoHorizontalView(BOOL bAutoHorizontal);

	IFXRESULT IFXAPI SetFOVx(F32 fFOV);

	IFXRESULT IFXAPI SetFOVy(F32 fFOV);

	IFXRESULT IFXAPI SetOrthoHeight(F32 fHeight);

	IFXRESULT IFXAPI SetOrthoWidth(F32 fWidth);

	IFXRESULT IFXAPI SetNearClip(F32 fNearClip);

	IFXRESULT IFXAPI SetFarClip(F32 fFarClip);

	IFXRESULT IFXAPI SetPixelAspect(F32 fPixelAspect);

	IFXRESULT IFXAPI SetProjectionRect(const IFXF32Rect& rcProjection);

	IFXRESULT IFXAPI SetViewport(const IFXRect& rcViewport);

	IFXenum IFXAPI GetProjectionMode() const;

	BOOL IFXAPI GetAutoHorizontal() const;

	BOOL IFXAPI GetUseProjectionRect() const;

	F32 IFXAPI GetFOVx() const;

	F32 IFXAPI GetFOVy() const;

	F32 IFXAPI GetOrthoHeight() const;

	F32 IFXAPI GetOrthoWidth() const;

	F32 IFXAPI GetNearClip() const;

	F32 IFXAPI GetFarClip() const;

	F32 IFXAPI GetPixelAspect() const;

	const IFXF32Rect& IFXAPI GetProjectionRect() const;

	const IFXRect& IFXAPI GetViewport() const;

	void IFXAPI InitData();

protected:
	IFXenum		m_eProjectionMode;
	BOOL		m_bAutoHorizontal;
	BOOL		m_bUseProjectionRect;
	F32			m_fFOVx;
	F32			m_fFOVy;
	F32			m_fFOVyDeg;
	F32			m_fOrthoHeight;
	F32			m_fOrthoWidth;
	F32			m_fNearClip;
	F32			m_fFarClip;
	F32			m_fPixelAspect;
	IFXRect	m_rcViewport;
	IFXF32Rect	m_rcProjection;
};

IFXINLINE IFXRenderView::IFXRenderView()
{
	InitData();
}

IFXINLINE IFXRenderView::~IFXRenderView()
{

}

IFXINLINE void IFXRenderView::InitData()
{
	m_eProjectionMode = IFX_PERSPECTIVE3;
	m_bAutoHorizontal = FALSE;
	m_bUseProjectionRect = FALSE;
	m_fFOVx = IFXTO_RAD * 40;
	m_fFOVy = IFXTO_RAD * 30;
	m_fFOVyDeg = 30;
	m_fOrthoHeight = 200;
	m_fOrthoWidth = 333;
	m_fNearClip = 1.0f;
	m_fFarClip = 1000.0f;
	m_rcViewport.Set(0,0,1,1);
	m_rcProjection.Set(1,1,1,1);
	m_fPixelAspect = 1.0f;
}

IFXINLINE IFXRESULT IFXRenderView::SetProjectionMode(IFXenum eMode)
{
	IFXRESULT rc = IFX_OK;

	if(m_eProjectionMode != eMode)
	{
		switch(eMode)
		{
		case IFX_PERSPECTIVE3:
		case IFX_ORTHOGRAPHIC:
			m_eProjectionMode = eMode;
			break;
		case IFX_PERSPECTIVE2:
		case IFX_PERSPECTIVE1:
			rc = IFX_E_UNSUPPORTED;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderView::SetAutoHorizontalView(BOOL bAutoHorizontal)
{
	m_bAutoHorizontal = bAutoHorizontal;

	return IFX_OK;
}

IFXINLINE IFXRESULT IFXRenderView::SetUseProjectionRect(BOOL bUseProjRect)
{
	m_bUseProjectionRect =  bUseProjRect;

	return IFX_OK;
}

IFXINLINE IFXRESULT IFXRenderView::SetFOVx(F32 fFOV)
{
	IFXRESULT rc = IFX_OK;

	if(fFOV <= 0 || fFOV > 180)
	{
		rc = IFX_E_INVALID_RANGE;
	}
	else if(m_fFOVx != fFOV)
	{
		fFOV = IFXTO_RAD * fFOV;
		m_fFOVx = fFOV;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderView::SetFOVy(F32 fFOV)
{
	IFXRESULT rc = IFX_OK;

	if(fFOV <= 0 || fFOV > 180)
	{
		rc = IFX_E_INVALID_RANGE;
	}
	else if(m_fFOVyDeg != fFOV)
	{
		m_fFOVyDeg = fFOV;
		m_fFOVy = fFOV * IFXTO_RAD;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderView::SetOrthoHeight(F32 fHeight)
{
	IFXRESULT rc = IFX_OK;

	if(fHeight <= 0)
	{
		rc = IFX_E_INVALID_RANGE;
	}
	else if(m_fOrthoHeight != fHeight)
	{
		m_fOrthoHeight = fHeight;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderView::SetOrthoWidth(F32 fWidth)
{
	IFXRESULT rc = IFX_OK;

	if(fWidth <= 0)
	{
		rc = IFX_E_INVALID_RANGE;
	}
	else if(m_fOrthoWidth != fWidth)
	{
		m_fOrthoWidth = fWidth;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderView::SetNearClip(F32 fNearClip)
{
	IFXRESULT rc = IFX_OK;

	if(fNearClip <= 0)
	{
		rc = IFX_E_INVALID_RANGE;
	}
	else if(m_fNearClip != fNearClip)
	{
		m_fNearClip = fNearClip;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderView::SetFarClip(F32 fFarClip)
{
	IFXRESULT rc = IFX_OK;

	if(fFarClip <= 0)
	{
		rc = IFX_E_INVALID_RANGE;
	}
	else
	{
		m_fFarClip = fFarClip;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderView::SetPixelAspect(F32 fPixelAspect)
{
	IFXRESULT rc = IFX_OK;

	if(fPixelAspect == 0)
	{
		rc = IFX_E_INVALID_RANGE;
	}
	else
	{
		m_fPixelAspect = fPixelAspect;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderView::SetProjectionRect(const IFXF32Rect& rcProjection)
{
	IFXRESULT rc = IFX_OK;

	if(rcProjection.m_X <=0 || rcProjection.m_Y <= 0)
	{
		rc = IFX_E_INVALID_RANGE;
	}
	else
	{
		m_rcProjection = rcProjection;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderView::SetViewport(const IFXRect& rcViewport)
{
	IFXRESULT rc = IFX_OK;

	if(rcViewport.m_Width <= 0 || rcViewport.m_Height <= 0)
	{
		rc = IFX_E_INVALID_RANGE;
	}
	else
	{
		m_rcViewport = rcViewport;
	}

	return rc;
}

IFXINLINE IFXenum IFXRenderView::GetProjectionMode() const
{
	return m_eProjectionMode;
}

IFXINLINE BOOL IFXRenderView::GetAutoHorizontal() const
{
	return m_bAutoHorizontal;
}

IFXINLINE BOOL IFXRenderView::GetUseProjectionRect() const
{
	return m_bUseProjectionRect;
}

IFXINLINE F32 IFXRenderView::GetFOVx() const
{
	return IFXTO_DEG * m_fFOVx;
}

IFXINLINE F32 IFXRenderView::GetFOVy() const
{
	return m_fFOVyDeg;
}

IFXINLINE F32 IFXRenderView::GetOrthoHeight() const
{
	return m_fOrthoHeight;
}

IFXINLINE F32 IFXRenderView::GetOrthoWidth() const
{
	return m_fOrthoWidth;
}

IFXINLINE F32 IFXRenderView::GetNearClip() const
{
	return m_fNearClip;
}

IFXINLINE F32 IFXRenderView::GetFarClip() const
{
	return m_fFarClip;
}

IFXINLINE F32 IFXRenderView::GetPixelAspect() const
{
	return m_fPixelAspect;
}

IFXINLINE const IFXF32Rect& IFXRenderView::GetProjectionRect() const
{
	return m_rcProjection;
}

IFXINLINE const IFXRect& IFXRenderView::GetViewport() const
{
	return m_rcViewport;
}

#endif
