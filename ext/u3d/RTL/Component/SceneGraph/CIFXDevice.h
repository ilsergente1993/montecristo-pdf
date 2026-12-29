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
//
//  CIFXDevice.h
//
//	DESCRIPTION
//
//	NOTES
//
//***************************************************************************

#ifndef __CIFXDEVICE_H__
#define __CIFXDEVICE_H__

#include "CArrayList.h"
#include "IFXDevice.h"
#include "IFXView.h"
#include "IFXPerformanceTimer.h"
#include "IFXScheduler.h"
#include "IFXRenderWindow.h"

#define MAX_FRAME_RATES_TO_AVERAGE 128

class CIFXDevice : public IFXDevice
{
	CIFXDevice();
	virtual ~CIFXDevice();
	friend IFXRESULT IFXAPI_CALLTYPE CIFXDevice_Factory(IFXREFIID iid, void** ppv);

public:

	U32 IFXAPI        AddRef ();
	U32 IFXAPI        Release ();
	IFXRESULT IFXAPI  QueryInterface (IFXREFIID riid, void **ppv);

	IFXRESULT IFXAPI Initialize();

	IFXRESULT IFXAPI AppendView(
						IFXView*	pView,
						U32			viewInstance );
	IFXRESULT IFXAPI GetView(
						U32			index,
						IFXView**	ppView,
						U32*		pViewInstance );
	IFXRESULT IFXAPI GetViewCount(
						U32&		rViewCount );
	IFXRESULT IFXAPI RemoveLastView();

	IFXRESULT IFXAPI GetWindowSize(IFXRect& rcWindow) const;
	IFXRESULT IFXAPI Render();

	IFXRESULT IFXAPI SetWindow(IFXRenderWindow& rWindow);
	IFXRESULT IFXAPI SetDTS(BOOL bDTS);
	IFXRESULT IFXAPI SetWindowPtr(IFXHANDLE pvWindow);
	IFXRESULT IFXAPI SetWindowSize(const IFXRect& rcWindow);
	IFXRESULT IFXAPI SetTransparent(BOOL bTransparent);

	IFXRESULT IFXAPI GetAAEnabled(IFXenum& bAAEnabled);
	IFXRESULT IFXAPI SetAAEnabled(IFXenum  bAAEnabled);

	IFXRESULT IFXAPI GetAAMode(IFXenum& eAAMode);
	IFXRESULT IFXAPI SetAAMode(IFXenum  eAAMode);

	IFXRESULT IFXAPI GetRenderCaps(IFXRenderCaps& rCaps);

	IFXRESULT IFXAPI SetRenderer(U32 uRenderId);
	IFXRESULT IFXAPI GetRenderer(U32& uRenderId);

	IFXRESULT IFXAPI GetTargetFramerate(F32 *pfTargetFramerate);
	IFXRESULT IFXAPI SetTargetFramerate (F32 fTargetFramerate);
	IFXRESULT IFXAPI GetUseTargetFramerate(U32 *puUseTargetFramerate);
	IFXRESULT IFXAPI SetUseTargetFramerate (U32 uUseTargetFramerate);

	IFXRESULT IFXAPI SetPixelAspect(F32 fAspect);

	IFXRESULT IFXAPI ClearRenderInfo();
	U32		  IFXAPI GetRenderInfo(IFXenum eRenderInfo);

private:

	struct ViewData
	{
		IFXView	*m_pView;
		U32		m_instance;
	};

	typedef CArrayList<ViewData>	ViewDataList;

	void IFXAPI SetRenderFrameCount(IFXView* pView);

	U32 m_uRefCount;

	IFXRenderContextPtr m_spRenderContext;
	IFXRenderWindow		m_RenderWindow;
	U32					m_uRenderId;
	U32					m_uNumDevices;
	ViewDataList		*m_pViewDataList;
	IFXPerformanceTimer	*m_pTimer;
	F32					m_fFramerate;
	U32					m_uUseTargetFramerate;
	F32					m_fTargetFramerate;
	F32					m_fTempo;
	U32					m_uTimeStampRingValues[MAX_FRAME_RATES_TO_AVERAGE];
	U32					m_uTimeStampRingHead;
	U32					m_uFrameRatesToAverage;
	F32					m_fPixelAspect;
};

#endif
