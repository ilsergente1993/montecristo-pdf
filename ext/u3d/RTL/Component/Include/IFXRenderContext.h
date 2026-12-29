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
// IFXRender interface class
#ifndef IFX_RENDERCONTEXT_H
#define IFX_RENDERCONTEXT_H

#include "IFXMesh.h"
#include "IFXTextureObject.h"
#include "IFXRenderServices.h"

class IFXTextureObject;
class IFXRenderWindow;

IFXDEFINE_GUID(IID_IFXRenderContext,
			   0x33f57ea5, 0x8e6e, 0x44f5, 0x9b, 0x82, 0x7b, 0x18, 0xac, 0x9d, 0x16, 0x1);

#define IFXRESULT_COMPONENT_RENDER (0x0666 << 16)

#define IFX_W_NEED_TEXTURE_DATA MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_RENDER, 0x0001 )
#define IFX_E_NEED_RESET    MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_RENDER, 0x0002 )
#define IFX_E_INVALID_VIEWPORT  MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_RENDER, 0x0003 )

#include "IFXEnums.h"

#include "IFXRenderHelpers.h"
#include "IFXRenderCaps.h"
#include "IFXRenderBlend.h"
#include "IFXRenderClear.h"
#include "IFXRenderFog.h"
#include "IFXRenderLight.h"
#include "IFXRenderMaterial.h"
#include "IFXRenderStencil.h"
#include "IFXRenderTexUnit.h"
#include "IFXRenderView.h"

class IFXRenderContext : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Initialize()=0;

	virtual IFXRESULT IFXAPI SetRenderer(U32 uRenderId)=0;

	virtual U32 IFXAPI GetRenderer()=0;

	virtual IFXRESULT IFXAPI GetCaps(IFXRenderCaps& rCaps)=0;

	virtual IFXRESULT IFXAPI GetPerformanceData(IFXenum eData, U32& ruData)=0;

	virtual IFXRESULT IFXAPI ClearPerformanceData()=0;

	virtual IFXRESULT IFXAPI GetRenderServices(IFXRenderServices*& pServices)=0;

	virtual IFXenum   IFXAPI GetColorFormat()=0;

	virtual IFXRESULT IFXAPI Enable(IFXenum eParam)=0;

	virtual IFXRESULT IFXAPI Disable(IFXenum eParam)=0;

	virtual IFXRESULT IFXAPI SetBlend(IFXRenderBlend& rBlend)=0;

	virtual IFXRESULT IFXAPI SetFog(IFXRenderFog& rFog)=0;

	virtual IFXRESULT IFXAPI SetLight(IFXenum eLightId, IFXRenderLight& rLight)=0;

	virtual IFXRESULT IFXAPI GetGlobalAmbient(IFXVector4& vColor)=0;

	virtual IFXRESULT IFXAPI SetGlobalAmbient(const IFXVector4& vColor)=0;

	virtual IFXRESULT IFXAPI SetMaterial(IFXRenderMaterial& rMat)=0;

	virtual IFXRESULT IFXAPI SetStencil(IFXRenderStencil& rStencil)=0;

	virtual IFXRESULT IFXAPI SetTexture(IFXTextureObject& rTexture)=0;

	virtual IFXRESULT IFXAPI SetTextureUnit(IFXenum eTexUnit, IFXRenderTexUnit& rTexUnit)=0;

	virtual IFXRESULT IFXAPI SetConstantColor(const IFXVector4& vColor)=0;

	virtual IFXRESULT IFXAPI SetView(IFXRenderView& rView)=0;

	virtual IFXRESULT IFXAPI SetWindow(IFXRenderWindow& rWindow)=0;

	virtual IFXRESULT IFXAPI GetWindow(IFXRenderWindow& rWindow)=0;

	virtual IFXRESULT IFXAPI GetNumDevices(IFXRenderWindow& rWindow, U32& uNumDevices)=0;

	virtual IFXRESULT IFXAPI SetDevice(U32 uDevice)=0;

	virtual IFXRESULT IFXAPI Clear(const IFXRenderClear& rClear)=0;

	virtual IFXRESULT IFXAPI DrawMeshLines(IFXMesh& rMesh)=0;

	virtual IFXRESULT IFXAPI DrawMeshPoints(IFXMesh& rMesh)=0;

	virtual IFXRESULT IFXAPI DrawMesh(IFXMesh& rMesh)=0;

	virtual IFXRESULT IFXAPI DeleteTexture(U32 uTexId)=0;

	virtual IFXRESULT IFXAPI SetWorldMatrix(const IFXMatrix4x4& mView)=0;

	virtual IFXRESULT IFXAPI SetViewMatrix(const IFXMatrix4x4& mView)=0;

	virtual const IFXMatrix4x4& IFXAPI GetViewMatrix()=0;

	virtual const IFXRenderView& IFXAPI GetView() const = 0;

	virtual IFXRESULT IFXAPI SetDepthMode(IFXenum eDepthMode)=0;

	virtual IFXRESULT IFXAPI SetCullMode(IFXenum eCullMode)=0;

	virtual IFXRESULT IFXAPI SetLineOffset(U32 uOffset)=0;

	virtual IFXRESULT IFXAPI GetFrustumPlaneNormals(IFXVector3* pvPlaneNormals)=0;

	virtual IFXRESULT IFXAPI Swap()=0;

	virtual IFXRESULT IFXAPI GetTransformMatrix(IFXMatrix4x4& rMatrix)=0;

	virtual U32 IFXAPI CalculateNumPasses()=0;

	virtual IFXRESULT IFXAPI ConfigureRenderPass(U32 uRenderPass)=0;

	virtual void IFXAPI Reset()=0;

protected:
	IFXRenderContext() {}
	virtual ~IFXRenderContext() {}
};

typedef IFXSmartPtr<IFXRenderContext> IFXRenderContextPtr;

#endif
