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
// IFXRenderFog.h
// DO NOT INCLUDE THIS DIRECTLY!!!!!
// This is included with IFXRender.h
#ifndef IFX_RENDER_FOG_H
#define IFX_RENDER_FOG_H

class IFXRenderFog
{
public:

	IFXRenderFog();
	virtual ~IFXRenderFog();

	IFXRESULT IFXAPI SetMode(IFXenum eMode);

	IFXRESULT IFXAPI SetColor(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetLinearNear(F32 fNear);

	IFXRESULT IFXAPI SetFar(F32 fFar);

	IFXenum IFXAPI GetMode() const;

	const IFXVector4& IFXAPI GetColor() const;

	F32 IFXAPI GetLinearNear() const;

	F32 IFXAPI GetFar() const;

	void IFXAPI InitData();

protected:
	IFXenum		m_eMode;
	IFXVector4	m_vColor;
	F32			m_fLinearNear;
	F32			m_fFar;
};

IFXINLINE IFXRenderFog::IFXRenderFog()
{
	InitData();
}

IFXINLINE IFXRenderFog::~IFXRenderFog()
{

}

IFXINLINE void IFXRenderFog::InitData()
{
	m_eMode = IFX_FOG_EXP;
	m_vColor.Set(0,0,0,0);

	m_fLinearNear = 0.0f;
	m_fFar = 1000.0f;
}

IFXINLINE IFXRESULT IFXRenderFog::SetMode(IFXenum eMode)
{
	IFXRESULT rc = IFX_OK;

	if(m_eMode != eMode)
	{
		switch(eMode)
		{
		case IFX_FOG_LINEAR:
		case IFX_FOG_EXP:
		case IFX_FOG_EXP2:
			m_eMode = eMode;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderFog::SetColor(const IFXVector4& vColor)
{
	IFXRESULT rc = IFX_OK;

	m_vColor = vColor;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderFog::SetLinearNear(F32 fNear)
{
	IFXRESULT rc = IFX_OK;

	m_fLinearNear = fNear;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderFog::SetFar(F32 fFar)
{
	IFXRESULT rc = IFX_OK;

	m_fFar = fFar;

	return rc;
}

IFXINLINE IFXenum IFXRenderFog::GetMode() const
{
	return m_eMode;
}

IFXINLINE const IFXVector4& IFXRenderFog::GetColor() const
{
	return m_vColor;
}

IFXINLINE F32 IFXRenderFog::GetLinearNear() const
{
	return m_fLinearNear;
}

IFXINLINE F32 IFXRenderFog::GetFar() const
{
	return m_fFar;
}

#endif
