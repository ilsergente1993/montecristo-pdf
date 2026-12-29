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
// IFXRenderLight.h
// DO NOT INCLUDE THIS DIRECTLY!!!!!
// This is included with IFXRenderContext.h
#ifndef IFX_RENDER_LIGHT_H
#define IFX_RENDER_LIGHT_H

#include <float.h>
#include "IFXMatrix4x4.h"

class IFXRenderLight
{
public:

	IFXRenderLight();
	virtual ~IFXRenderLight();

	IFXRESULT IFXAPI SetType(IFXenum eType);

	IFXRESULT IFXAPI SetAmbient(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetDiffuse(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetSpecular(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetIntensity(F32 fIntensity);

	IFXRESULT IFXAPI SetAttenuation(const IFXVector3& vAtten);

	IFXRESULT IFXAPI SetWorldMatrix(const IFXMatrix4x4& mMatrix);

	IFXRESULT IFXAPI SetSpotDecay(BOOL bDecay);

	IFXRESULT IFXAPI SetSpotInnerAngle(F32 fAngle);

	IFXRESULT IFXAPI SetSpotOuterAngle(F32 fAngle);

	IFXRESULT IFXAPI SetRange(F32 fRange);

	IFXenum IFXAPI GetType() const;

	const IFXVector4& IFXAPI GetAmbient() const;

	const IFXVector4& IFXAPI GetDiffuse() const;

	const IFXVector4& IFXAPI GetSpecular() const;

	F32	IFXAPI GetIntensity() const;

	const IFXVector3& IFXAPI GetAttenuation() const;

	const IFXMatrix4x4& IFXAPI GetWorldMatrix() const;

	BOOL IFXAPI GetSpotDecay() const;

	F32 IFXAPI GetSpotInnerAngle() const;

	F32 IFXAPI GetSpotOuterAngle() const;

	F32 IFXAPI GetRange() const;

	void IFXAPI InitData();

protected:
	IFXenum		m_eType;
	IFXVector4	m_vAmbient;
	IFXVector4	m_vDiffuse;
	IFXVector4	m_vSpecular;
	F32			m_fIntensity;
	IFXVector3	m_vAttenuation;
	IFXMatrix4x4 m_mWorldMatrix;
	BOOL		m_bSpotDecay;
	F32			m_fSpotInnerAngle;
	F32			m_fSpotOuterAngle;
	F32			m_fLightRange;
};

IFXINLINE IFXRenderLight::IFXRenderLight()
{
	InitData();
}

IFXINLINE IFXRenderLight::~IFXRenderLight()
{

}

IFXINLINE void IFXRenderLight::InitData()
{
	m_eType = IFX_DIRECTIONAL;
	m_vAmbient.Set(0,0,0,0);
	m_vDiffuse.Set(1,1,1,1);
	m_vSpecular.Set(1,1,1,1);
	m_fIntensity = 1.0f;
	m_vAttenuation.Set(1,0,0);
	m_mWorldMatrix.Reset();
	m_bSpotDecay = TRUE;
	m_fSpotInnerAngle = 0;
	m_fSpotOuterAngle = 90;
	m_fLightRange = sqrtf(FLT_MAX);
}

IFXINLINE IFXRESULT IFXRenderLight::SetType(IFXenum eType)
{
	IFXRESULT rc = IFX_OK;

	if(m_eType != eType)
	{
		switch(eType)
		{
		case IFX_AMBIENT:
		case IFX_POINT:
		case IFX_SPOT:
		case IFX_DIRECTIONAL:
			m_eType = eType;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderLight::SetAmbient(const IFXVector4& vColor)
{
	IFXRESULT rc = IFX_OK;

	m_vAmbient = vColor;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderLight::SetDiffuse(const IFXVector4& vColor)
{
	IFXRESULT rc = IFX_OK;

	m_vDiffuse = vColor;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderLight::SetSpecular(const IFXVector4& vColor)
{
	IFXRESULT rc = IFX_OK;

	m_vSpecular = vColor;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderLight::SetIntensity(F32 fIntensity)
{
	m_fIntensity = fIntensity;

	return IFX_OK;
}

IFXINLINE IFXRESULT IFXRenderLight::SetAttenuation(const IFXVector3& vAtten)
{
	IFXRESULT rc = IFX_OK;

	if(! (m_vAttenuation == vAtten) )
	{
		if(vAtten == IFXVector3(0,0,0))
		{
			rc = IFX_E_INVALID_RANGE;
		}
		else
		{
			m_vAttenuation = vAtten;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderLight::SetWorldMatrix(const IFXMatrix4x4& mMatrix)
{
	IFXRESULT rc = IFX_OK;

	m_mWorldMatrix = mMatrix;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderLight::SetSpotDecay(BOOL bDecay)
{
	IFXRESULT rc = IFX_OK;

	m_bSpotDecay = bDecay;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderLight::SetSpotInnerAngle(F32 fAngle)
{
	IFXRESULT rc = IFX_OK;

	m_fSpotInnerAngle = fAngle;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderLight::SetSpotOuterAngle(F32 fAngle)
{
	IFXRESULT rc = IFX_OK;

	m_fSpotOuterAngle = fAngle;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderLight::SetRange(F32 fRange)
{
	IFXRESULT rc = IFX_OK;

	if(m_fLightRange != fRange)
	{
		if(fRange < sqrtf(FLT_MAX))
		{
			m_fLightRange = fRange;
		}
		else
		{
			fRange = sqrtf(FLT_MAX);
		}
	}

	return rc;
}

IFXINLINE IFXenum IFXRenderLight::GetType() const
{
	return m_eType;
}

IFXINLINE const IFXVector4& IFXRenderLight::GetAmbient() const
{
	return m_vAmbient;
}

IFXINLINE const IFXVector4& IFXRenderLight::GetDiffuse() const
{
	return m_vDiffuse;
}

IFXINLINE const IFXVector4& IFXRenderLight::GetSpecular() const
{
	return m_vSpecular;
}

IFXINLINE F32 IFXRenderLight::GetIntensity() const
{
	return m_fIntensity;
}

IFXINLINE const IFXVector3& IFXRenderLight::GetAttenuation() const
{
	return m_vAttenuation;
}

IFXINLINE const IFXMatrix4x4& IFXRenderLight::GetWorldMatrix() const
{
	return m_mWorldMatrix;
}

IFXINLINE BOOL IFXRenderLight::GetSpotDecay() const
{
	return m_bSpotDecay;
}

IFXINLINE F32 IFXRenderLight::GetSpotInnerAngle() const
{
	return m_fSpotInnerAngle;
}

IFXINLINE F32 IFXRenderLight::GetSpotOuterAngle() const
{
	return m_fSpotOuterAngle;
}

IFXINLINE F32 IFXRenderLight::GetRange() const
{
	return m_fLightRange;
}

#endif
