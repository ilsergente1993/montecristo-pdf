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
// IFXRenderWindow.h
// DO NOT INCLUDE THIS DIRECTLY!!!!!
// This is included with IFXRenderContext.h
#ifndef IFX_RENDER_WINDOW_H
#define IFX_RENDER_WINDOW_H

#include "IFXOSRender.h"

class IFXRenderWindow
{
public:

	IFXRenderWindow();
	virtual ~IFXRenderWindow();

	IFXRESULT IFXAPI SetAntiAliasingMode(IFXenum eAAMode);

	IFXRESULT IFXAPI SetAntiAliasingEnabled(IFXenum eAAEnabled);

	IFXRESULT IFXAPI SetDTS(BOOL bDTS);

	IFXRESULT IFXAPI SetTransparent(BOOL bTransparent);

	IFXRESULT IFXAPI SetWindowSize(const IFXRect& rcWindow);

	IFXRESULT IFXAPI SetWindowPtr(IFXHANDLE pvWindow);

	IFXenum IFXAPI GetAntiAliasingEnabled() const;

	IFXenum IFXAPI GetAntiAliasingMode() const;

	BOOL IFXAPI GetDTS() const;

	BOOL IFXAPI GetTransparent() const;

	const IFXRect& IFXAPI GetWindowSize() const;

	IFXHANDLE IFXAPI GetWindowPtr() const;
	IFXHANDLE IFXAPI GetHDC() const;

	void IFXAPI GetWindowSizeVC(IFXRect& rcIn) const;

	void IFXAPI InitData();

	BOOL IFXAPI SetDirtyWindow(IFXRenderWindow& window);

#if defined( RENDERING ) && ( defined( LINUX ) || defined( __linux__ ) )
	XVisualInfo* IFXAPI GetVisual() const;
	Window GetDrawable() const;
	IFXRESULT IFXAPI SetVisual(XVisualInfo* visInfo);
	IFXRESULT IFXAPI SetDrawable(const Window drawable);
#endif

protected:
	IFXenum		m_eAAEnabled;
	IFXenum		m_eAAMode;
	BOOL		m_bDirectToScreen;
	BOOL		m_bTransparent;
	IFXRect		m_rcWindow;
	IFXHANDLE	m_pvWindow;
#ifdef WIN32
	IFXHANDLE	m_pDC;
#endif
#if defined( RENDERING ) && ( defined( LINUX ) || defined( __linux__ ) )
	Window		m_Window;
	XVisualInfo *m_pVisInfo;
#endif
};

#endif
