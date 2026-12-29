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
// IFXRenderMaterial.h
// DO NOT INCLUDE THIS DIRECTLY!!!!!
// This is included with IFXRender.h
#ifndef IFX_RENDER_MATERIAL_H
#define IFX_RENDER_MATERIAL_H

class IFXRenderMaterial
{
public:

	IFXRenderMaterial();
	virtual ~IFXRenderMaterial();

	IFXRESULT IFXAPI SetEmissive(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetAmbient(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetDiffuse(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetSpecular(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetShininess(F32 fShininess);

	IFXRESULT IFXAPI SetFastSpecular(BOOL bEnabled);

	IFXRESULT IFXAPI SetRenderStyle(IFXenum eStyle);

	IFXRESULT IFXAPI SetShadeModel(IFXenum eShadeModel);

	IFXRESULT IFXAPI SetUseVertexColors(BOOL bUserVertexColor);

	const IFXVector4& IFXAPI GetEmissive() const;

	const IFXVector4& IFXAPI GetAmbient() const;

	const IFXVector4& IFXAPI GetDiffuse() const;

	const IFXVector4& IFXAPI GetSpecular() const;

	F32		IFXAPI GetShininess() const;

	BOOL	IFXAPI GetFastSpecular() const;

	IFXenum IFXAPI GetRenderStyle() const;

	IFXenum IFXAPI GetShadeModel() const;

	BOOL	IFXAPI	GetUseVertexColors() const;

	void IFXAPI InitData();

protected:
	IFXVector4	m_vEmissive;
	IFXVector4	m_vAmbient;
	IFXVector4	m_vDiffuse;
	IFXVector4	m_vSpecular;
	F32			m_fShininess;
	BOOL		m_bFastSpecular;

	BOOL m_bUseVertexColors;

	IFXenum m_eRenderStyle;
	IFXenum m_eShadeModel;
};

IFXINLINE IFXRenderMaterial::IFXRenderMaterial()
{
	InitData();
}

IFXINLINE IFXRenderMaterial::~IFXRenderMaterial()
{

}

IFXINLINE void IFXRenderMaterial::InitData()
{
	m_vEmissive.Set(0,0,0,1);
	m_vAmbient.Set(0.75f,0.75f,0.75f,1);
	m_vDiffuse.Set(0,0,0,1);
	m_vSpecular.Set(0,0,0,1);
	m_fShininess = 0;
	m_bFastSpecular = FALSE;
	m_eRenderStyle = IFX_FILLED;
	m_eShadeModel = IFX_SMOOTH;

	m_bUseVertexColors = FALSE;
}

IFXINLINE IFXRESULT IFXRenderMaterial::SetEmissive(const IFXVector4& vColor)
{
	IFXRESULT rc = IFX_OK;

	m_vEmissive = vColor;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderMaterial::SetAmbient(const IFXVector4& vColor)
{
	IFXRESULT rc = IFX_OK;

	m_vAmbient = vColor;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderMaterial::SetDiffuse(const IFXVector4& vColor)
{
	IFXRESULT rc = IFX_OK;

	m_vDiffuse = vColor;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderMaterial::SetSpecular(const IFXVector4& vColor)
{
	IFXRESULT rc = IFX_OK;

	m_vSpecular = vColor;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderMaterial::SetShininess(F32 fShininess)
{
	IFXRESULT rc = IFX_OK;

	m_fShininess= fShininess;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderMaterial::SetFastSpecular(BOOL bEnabled)
{
	IFXRESULT rc = IFX_OK;

	m_bFastSpecular = bEnabled;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderMaterial::SetRenderStyle(IFXenum eStyle)
{
	IFXRESULT rc = IFX_OK;

	switch(eStyle)
	{
	case IFX_FILLED:
	case IFX_WIREFRAME:
	case IFX_POINTS:
		m_eRenderStyle = eStyle;
		break;
	default:
		rc = IFX_E_INVALID_RANGE;
		break;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderMaterial::SetShadeModel(IFXenum eShadeModel)
{
	IFXRESULT rc = IFX_OK;

	switch(eShadeModel)
	{
	case IFX_SMOOTH:
	case IFX_FLAT:
		m_eShadeModel = eShadeModel;
		break;
	default:
		rc = IFX_E_INVALID_RANGE;
		break;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderMaterial::SetUseVertexColors(BOOL bUseVertexColor)
{
	IFXRESULT rc = IFX_OK;

	m_bUseVertexColors = bUseVertexColor;

	return rc;
}

IFXINLINE const IFXVector4& IFXRenderMaterial::GetEmissive() const
{
	return m_vEmissive;
}

IFXINLINE const IFXVector4& IFXRenderMaterial::GetAmbient() const
{
	return m_vAmbient;
}

IFXINLINE const IFXVector4& IFXRenderMaterial::GetDiffuse() const
{
	return m_vDiffuse;
}

IFXINLINE const IFXVector4& IFXRenderMaterial::GetSpecular() const
{
	return m_vSpecular;
}

IFXINLINE F32 IFXRenderMaterial::GetShininess() const
{
	return m_fShininess;
}

IFXINLINE BOOL IFXRenderMaterial::GetFastSpecular() const
{
	return m_bFastSpecular;
}

IFXINLINE IFXenum IFXRenderMaterial::GetRenderStyle() const
{
	return m_eRenderStyle;
}

IFXINLINE IFXenum IFXRenderMaterial::GetShadeModel() const
{
	return m_eShadeModel;
}

IFXINLINE BOOL IFXRenderMaterial::GetUseVertexColors() const
{
	return m_bUseVertexColors;
}

#endif
