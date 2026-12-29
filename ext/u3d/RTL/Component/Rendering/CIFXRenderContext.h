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
// CIFXRenderContext.h
#ifndef CIFX_RENDER_CONTEXT_H
#define CIFX_RENDER_CONTEXT_H

#include "CIFXRenderServices.h"
#include "IFXRenderWindow.h"

class CIFXRenderContext : virtual public IFXRenderContext, virtual public IFXUnknown
{
	U32 m_refCount;
public:
	U32 IFXAPI  AddRef ();
	U32 IFXAPI  Release ();
	IFXRESULT IFXAPI  QueryInterface (IFXREFIID interfaceId, void** ppInterface);

	friend IFXRESULT IFXAPI_CALLTYPE CIFXRenderContextFactory(IFXREFIID intId, void** ppUnk);

	IFXRESULT IFXAPI Initialize();

	IFXRESULT IFXAPI SetRenderer(U32 uRenderId);

	U32 IFXAPI GetRenderer() { return m_uRenderId; }

	IFXRESULT IFXAPI GetCaps(IFXRenderCaps& rCaps);

	IFXRESULT IFXAPI GetPerformanceData(IFXenum eData, U32& ruData);

	IFXRESULT IFXAPI ClearPerformanceData();

	IFXRESULT IFXAPI GetRenderServices(IFXRenderServices*& pServices);

	IFXenum   IFXAPI GetColorFormat();

	IFXRESULT IFXAPI Enable(IFXenum eParam);

	IFXRESULT IFXAPI Disable(IFXenum eParam);

	IFXRESULT IFXAPI SetBlend(IFXRenderBlend& rBlend);

	IFXRESULT IFXAPI SetFog(IFXRenderFog& rFog);

	IFXRESULT IFXAPI SetLight(U32 uLightId, IFXRenderLight& rLight);

	IFXRESULT IFXAPI GetGlobalAmbient(IFXVector4& vColor);

	IFXRESULT IFXAPI SetGlobalAmbient(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetMaterial(IFXRenderMaterial& rMat);

	IFXRESULT IFXAPI SetStencil(IFXRenderStencil& rStencil);

	IFXRESULT IFXAPI SetTexture(IFXTextureObject& rTexture);

	IFXRESULT IFXAPI SetTextureUnit(IFXenum eTexUnit, IFXRenderTexUnit& rTexUnit);

	virtual IFXRESULT IFXAPI SetConstantColor(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetView(IFXRenderView& rView);

	IFXRESULT IFXAPI SetWindow(IFXRenderWindow& rWindow);
	IFXRESULT IFXAPI GetWindow(IFXRenderWindow& rWindow);

	IFXRESULT IFXAPI GetNumDevices(IFXRenderWindow& rWindow, U32& uNumDevices);

	virtual IFXRESULT IFXAPI SetDevice(U32 uDevice);

	IFXRESULT IFXAPI Clear(const IFXRenderClear& rClear);

	IFXRESULT IFXAPI DrawMeshLines(IFXMesh& rMesh);

	IFXRESULT IFXAPI DrawMeshPoints(IFXMesh& rMesh);

	IFXRESULT IFXAPI DrawMesh(IFXMesh& rMesh);

	IFXRESULT IFXAPI DeleteTexture(U32 uTexId);

	IFXRESULT IFXAPI SetViewMatrix(const IFXMatrix4x4& mView);

	const IFXMatrix4x4& IFXAPI GetViewMatrix();

	const IFXRenderView& IFXAPI GetView() const { return m_View; }

	IFXRESULT IFXAPI SetWorldMatrix(const IFXMatrix4x4& mView);

	IFXRESULT IFXAPI SetDepthMode(IFXenum eDepthMode);

	IFXRESULT IFXAPI SetCullMode(IFXenum eCullMode);

	IFXRESULT IFXAPI SetLineOffset(U32 uOffset);

	IFXRESULT IFXAPI GetFrustumPlaneNormals(IFXVector3* pvPlaneNormals);

	IFXRESULT IFXAPI GetTransformMatrix(IFXMatrix4x4& rMatrix);

	IFXRESULT IFXAPI Swap();

	virtual U32 IFXAPI CalculateNumPasses();

	virtual IFXRESULT IFXAPI ConfigureRenderPass(U32 uRenderPass);

	void IFXAPI Reset();

protected:
	CIFXRenderContext();
	virtual ~CIFXRenderContext();

	virtual IFXRESULT IFXAPI Destroy();

	void IFXAPI InitData();

	IFXRESULT IFXAPI Construct();

	virtual IFXRESULT IFXAPI CreateRender(U32 uMonitorNum, IFXRenderWindow& rWindow);

	IFXRESULT IFXAPI ConfigureTexturePass(U32 uRenderPass);
	IFXRESULT IFXAPI ConfigureSpecularPass();

	CIFXRenderServicesPtr m_pRS;

	IFXRenderPtr* m_ppRender;
	IFXMonitor* m_pMonitors;
	U32 m_uNumMonitors;
	IFXRect m_rcWindowVC;

	U32 m_uCurrentDevice;
	U32 m_uRenderId;

	IFXRenderCaps m_Caps;

	IFXRenderTexUnit  m_CurrTexUnit;
	IFXRenderTexUnit  m_pTexUnits[IFX_MAX_TEXUNITS];
	IFXRenderMaterial m_Material;
	IFXRenderMaterial m_CurrMaterial;
	IFXRenderBlend    m_Blend;
	IFXRenderBlend    m_CurrBlend;
	IFXVector4      m_pvConstantColors[IFX_MAX_TEXUNITS];
	IFXRenderView   m_View;
	BOOL        m_bCurrLighting;
	BOOL        m_bLighting;
	BOOL        m_pbLightEnabled[IFX_MAX_LIGHTS];
	BOOL        m_bCurrBlendEnabled;
	BOOL        m_bBlendEnabled;
	BOOL        m_bCurrAlphaTestEnabled;
	BOOL        m_bAlphaTestEnabled;
	BOOL        m_pbTexUnitEnabled[IFX_MAX_TEXUNITS];
	I32         m_ppiTexUnitMap[IFX_MAX_TEXUNITS][IFX_MAX_TEXUNITS];
	U32         m_uNumRenderPasses;
	BOOL        m_bSeparateSpecularPass;

	IFXRenderWindow   m_Window;
};
typedef IFXSmartPtr<CIFXRenderContext> CIFXRenderContextPtr;

#endif
