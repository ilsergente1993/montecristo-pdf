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
// IFXRenderBlend.h
// DO NOT INCLUDE THIS DIRECTLY!!!!!
// This is included with IFXRender.h
#ifndef IFX_RENDER_BLEND_H
#define IFX_RENDER_BLEND_H

class IFXRenderBlend
{
public:

	IFXRenderBlend();
	virtual ~IFXRenderBlend();

	IFXRESULT IFXAPI SetReference(F32 fRef);

	IFXRESULT IFXAPI SetTestFunc(IFXenum eFunc);

	IFXRESULT IFXAPI SetBlendFunc(IFXenum eFunc);

	F32 IFXAPI GetReference() const;

	IFXenum IFXAPI GetBlendFunc() const;

	IFXenum IFXAPI GetTestFunc() const;

	void IFXAPI InitData();

protected:
	F32		m_fRef;
	IFXenum	m_eBlendFunc;
	IFXenum	m_eTestFunc;
};

IFXINLINE IFXRenderBlend::IFXRenderBlend()
{
	InitData();
}

IFXINLINE IFXRenderBlend::~IFXRenderBlend()
{

}

IFXINLINE void IFXRenderBlend::InitData()
{
	m_fRef = 0;
	m_eBlendFunc = IFX_FB_ALPHA_BLEND;
	m_eTestFunc = IFX_ALWAYS;
}

IFXINLINE IFXRESULT IFXRenderBlend::SetReference(F32 fRef)
{
	IFXRESULT rc = IFX_OK;

	if(fRef > 1)
		fRef = 1;
	if(fRef < 0)
		fRef = 0;

	m_fRef = fRef;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderBlend::SetBlendFunc(IFXenum eFunc)
{
	IFXRESULT rc = IFX_OK;

	switch(eFunc)
	{
	case IFX_FB_ADD:
	case IFX_FB_MULT:
	case IFX_FB_ALPHA_BLEND:
	case IFX_FB_INV_ALPHA_BLEND:
	case IFX_FB_ADD_BLEND:
	case IFX_FB_INVISIBLE:
		m_eBlendFunc = eFunc;
		break;
	default:

        m_eBlendFunc = IFX_ALWAYS;
		break;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderBlend::SetTestFunc(IFXenum eFunc)
{
	IFXRESULT rc = IFX_OK;

	switch(eFunc)
	{
	case IFX_NEVER:
	case IFX_LESS:
	case IFX_GREATER:
	case IFX_EQUAL:
	case IFX_NOT_EQUAL:
	case IFX_LEQUAL:
	case IFX_GEQUAL:
	case IFX_ALWAYS:
		m_eTestFunc = eFunc;
		break;
	default:

        m_eTestFunc = IFX_ALWAYS;
		break;
	}

	return rc;
}

IFXINLINE F32 IFXRenderBlend::GetReference() const
{
	return m_fRef;
}

IFXINLINE IFXenum IFXRenderBlend::GetBlendFunc() const
{
	return m_eBlendFunc;
}

IFXINLINE IFXenum IFXRenderBlend::GetTestFunc() const
{
	return m_eTestFunc;
}

#endif
