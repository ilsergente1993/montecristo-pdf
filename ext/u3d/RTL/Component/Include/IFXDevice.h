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

#ifndef __IFXDEVICE_H__
#define __IFXDEVICE_H__

#include "IFXUnknown.h"
#include "IFXView.h"
#include "IFXRenderContext.h"

IFXDEFINE_GUID(IID_IFXDevice,
0x1fd3ad90, 0xa90e, 0x11d3, 0x94, 0xa5, 0x0, 0xa0, 0xc9, 0xa0, 0xfb, 0xae);

class IFXDevice : public IFXUnknown
{
public:

	#define	DEFAULT_TARGETFRAMERATE		30.0

	virtual IFXRESULT IFXAPI Initialize()=0;

	virtual IFXRESULT IFXAPI AppendView(
								IFXView*	pView,
								U32			viewInstance ) = 0;

	virtual IFXRESULT IFXAPI GetView(
								U32			index,
								IFXView**	ppView,
								U32*		pViewInstance ) = 0;

	virtual IFXRESULT IFXAPI GetViewCount(
								U32&		rViewCount ) = 0;

	virtual IFXRESULT IFXAPI RemoveLastView() = 0;

	virtual IFXRESULT IFXAPI GetWindowSize(IFXRect& rcWindow) const=0;

	virtual IFXRESULT IFXAPI Render()=0;

	virtual IFXRESULT IFXAPI SetWindow(IFXRenderWindow& rWindow)=0;

	virtual IFXRESULT IFXAPI SetWindowPtr(IFXHANDLE pvWindow)=0;
	virtual IFXRESULT IFXAPI SetDTS(BOOL bDTS)=0;

	virtual IFXRESULT IFXAPI SetWindowSize(const IFXRect& rcWindow)=0;

	virtual IFXRESULT IFXAPI SetTransparent(BOOL bTransparent)=0;

	virtual IFXRESULT IFXAPI GetAAEnabled(IFXenum& eAAEnabled)=0;

	virtual IFXRESULT IFXAPI SetAAEnabled(IFXenum  eAAEnabled)=0;

	virtual IFXRESULT IFXAPI GetAAMode(IFXenum& eAAMode)=0;

	virtual IFXRESULT IFXAPI SetAAMode(IFXenum  eAAMode)=0;

	virtual IFXRESULT IFXAPI GetRenderCaps(IFXRenderCaps& rCaps)=0;

	virtual IFXRESULT IFXAPI SetRenderer(U32 uRenderId)=0;

	virtual IFXRESULT IFXAPI GetRenderer(U32& uRenderId)=0;

	virtual IFXRESULT IFXAPI GetTargetFramerate(F32 *pfTargetFramerate)=0;

	virtual IFXRESULT IFXAPI SetTargetFramerate(F32 fTargetFramerate)=0;

	virtual IFXRESULT IFXAPI GetUseTargetFramerate(U32 *puUseTargetFramerate)=0;

	virtual IFXRESULT IFXAPI SetUseTargetFramerate (U32 uUseTargetFramerate)=0;

	virtual IFXRESULT IFXAPI SetPixelAspect(F32 fAspect)=0;

	virtual IFXRESULT IFXAPI ClearRenderInfo()=0;

	virtual U32		  IFXAPI GetRenderInfo(IFXenum eRenderInfo)=0;
};

#endif
