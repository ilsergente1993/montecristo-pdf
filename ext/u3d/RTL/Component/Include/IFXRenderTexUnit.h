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
// IFXRenderTexUnit.h
// DO NOT INCLUDE THIS DIRECTLY!!!!!
// This is included with IFXRenderContext.h
#ifndef IFX_RENDER_TEXUNIT_H
#define IFX_RENDER_TEXUNIT_H

class IFXRenderTexUnit
{
public:

	IFXRenderTexUnit();
	virtual ~IFXRenderTexUnit();

	IFXRESULT IFXAPI SetRGBInput0(IFXenum eInput);

	IFXRESULT IFXAPI SetRGBInput1(IFXenum eInput);

	IFXRESULT IFXAPI SetRGBInterpolatorSource(IFXenum eInput);

	IFXRESULT IFXAPI SetRGBBlendFunc(IFXenum eFunc);

	IFXRESULT IFXAPI SetAlphaInput0(IFXenum eInput);

	IFXRESULT IFXAPI SetAlphaInput1(IFXenum eInput);

	IFXRESULT IFXAPI SetAlphaInterpolatorSource(IFXenum eInput);

	IFXRESULT IFXAPI SetAlphaBlendFunc(IFXenum eFunc);

	IFXRESULT IFXAPI SetConstantColor(const IFXVector4& vColor);

	IFXRESULT IFXAPI SetTexCoordGen(IFXenum eGenMode);

	IFXRESULT IFXAPI SetTextureId(U32 uTexId);

	IFXRESULT IFXAPI SetTexRepeatU(BOOL bEnabled);

	IFXRESULT IFXAPI SetTexRepeatV(BOOL bEnabled);

	IFXRESULT IFXAPI SetTexRepeatW(BOOL bEnabled);

	IFXRESULT IFXAPI SetTextureTransform(const IFXMatrix4x4& mTexture);

	IFXRESULT IFXAPI SetTextureCoordinateSet(I32 iTexCoordSet);

	IFXenum IFXAPI GetRGBInput0() const;

	IFXenum IFXAPI GetRGBInput1() const;

	IFXenum IFXAPI GetRGBInterpolatorSource() const;

	IFXenum IFXAPI GetRGBBlendFunc() const;

	IFXenum IFXAPI GetAlphaInput0() const;

	IFXenum IFXAPI GetAlphaInput1() const;

	IFXenum IFXAPI GetAlphaInterpolatorSource() const;

	IFXenum IFXAPI GetAlphaBlendFunc() const;

	const IFXVector4& IFXAPI GetConstantColor() const;

	IFXenum IFXAPI GetTexCoordGen() const;

	U32 IFXAPI GetTextureId() const;

	BOOL IFXAPI GetTexRepeatU() const;

	BOOL IFXAPI GetTexRepeatV() const;

	BOOL IFXAPI GetTexRepeatW() const;

	const IFXMatrix4x4& IFXAPI GetTextureTransform() const;

	I32 IFXAPI GetTextureCoordinateSet() const;

	void IFXAPI InitData();

protected:
	IFXenum m_eRGBInput0;
	IFXenum m_eRGBInput1;
	IFXenum m_eRGBInterpSrc;
	IFXenum m_eRGBBlendFunc;
	IFXenum m_eAInput0;
	IFXenum m_eAInput1;
	IFXenum m_eAInterpSrc;
	IFXenum m_eABlendFunc;
	BOOL  m_bTexRepeatU;
	BOOL  m_bTexRepeatV;
	BOOL  m_bTexRepeatW;

	IFXVector4 m_vConstantColor;

	IFXenum m_eTexCoordGen;

	U32   m_uTexId;

	I32   m_iTexCoordSet;

	IFXMatrix4x4  m_mTexMatrix;
};

IFXINLINE IFXRenderTexUnit::IFXRenderTexUnit()
{
	InitData();
}

IFXINLINE IFXRenderTexUnit::~IFXRenderTexUnit()
{

}

IFXINLINE void IFXRenderTexUnit::InitData()
{
	m_eRGBInput0 = IFX_TEXTURE;
	m_eRGBInput1 = IFX_INCOMING;
	m_eRGBInterpSrc = IFX_CONSTANT;
	m_eRGBBlendFunc = IFX_MODULATE;
	m_eAInput0 = IFX_TEXTURE;
	m_eAInput1 = IFX_INCOMING;
	m_eAInterpSrc = IFX_CONSTANT;
	m_eABlendFunc = IFX_MODULATE;
	m_eTexCoordGen = IFX_NONE;
	m_bTexRepeatU = TRUE;
	m_bTexRepeatV = TRUE;
	m_bTexRepeatW = FALSE;

	m_vConstantColor.Set(1,1,1,1);

	m_uTexId = 1;

	m_iTexCoordSet = -1;

	m_mTexMatrix.Reset();
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetRGBInput0(IFXenum eInput)
{
	IFXRESULT rc = IFX_OK;

	if(m_eRGBInput0 != eInput)
	{
		IFXenum eModifiers = eInput & (IFX_INVERSE | IFX_ALPHA);
		eInput = eInput & ~(IFX_INVERSE | IFX_ALPHA);
		switch (eInput)
		{
		case IFX_INCOMING:
		case IFX_DIFFUSE:
		case IFX_TEXTURE:
		case IFX_CONSTANT:
			m_eRGBInput0 = eInput | eModifiers;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetRGBInput1(IFXenum eInput)
{
	IFXRESULT rc = IFX_OK;

	if(m_eRGBInput1 != eInput)
	{
		IFXenum eModifiers = eInput & (IFX_INVERSE | IFX_ALPHA);
		eInput = eInput & ~(IFX_INVERSE | IFX_ALPHA);
		switch (eInput)
		{
		case IFX_INCOMING:
		case IFX_DIFFUSE:
		case IFX_CONSTANT:
			m_eRGBInput1 = eInput | eModifiers;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetRGBInterpolatorSource(IFXenum eInput)
{
	IFXRESULT rc = IFX_OK;

	if(m_eRGBInterpSrc != eInput)
	{
		eInput &= ~(IFX_INVERSE | IFX_ALPHA);
		switch(eInput)
		{
		case IFX_INCOMING:
		case IFX_DIFFUSE:
		case IFX_CONSTANT:
		case IFX_TEXTURE:
			m_eRGBInterpSrc = eInput;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetRGBBlendFunc(IFXenum eFunc)
{
	IFXRESULT rc = IFX_OK;

	if(m_eRGBBlendFunc != eFunc)
	{
		switch(eFunc)
		{
		case IFX_SELECT_ARG0:
		case IFX_MODULATE:
		case IFX_MODULATE2X:
		case IFX_MODULATE4X:
		case IFX_ADD:
		case IFX_ADDSIGNED:
		case IFX_ADDSIGNED2X:
		case IFX_INTERPOLATE:
		case IFX_DOTPRODUCT3:
			m_eRGBBlendFunc = eFunc;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetAlphaInput0(IFXenum eInput)
{
	IFXRESULT rc = IFX_OK;

	if(m_eAInput0 != eInput)
	{
		IFXenum eModifiers = eInput & IFX_INVERSE;
		eInput = eInput & ~(IFX_INVERSE | IFX_ALPHA);
		switch (eInput)
		{
		case IFX_INCOMING:
		case IFX_DIFFUSE:
		case IFX_TEXTURE:
		case IFX_CONSTANT:
			m_eAInput0 = eInput | eModifiers;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetAlphaInput1(IFXenum eInput)
{
	IFXRESULT rc = IFX_OK;

	if(m_eAInput1 != eInput)
	{
		IFXenum eModifiers = eInput & IFX_INVERSE;
		eInput = eInput & ~(IFX_INVERSE | IFX_ALPHA);
		switch (eInput)
		{
		case IFX_INCOMING:
		case IFX_DIFFUSE:
		case IFX_TEXTURE:
		case IFX_CONSTANT:
			m_eAInput1 = eInput | eModifiers;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetAlphaInterpolatorSource(IFXenum eInput)
{
	IFXRESULT rc = IFX_OK;

	if(m_eAInterpSrc != eInput)
	{
		eInput &= ~(IFX_INVERSE | IFX_ALPHA);
		switch(eInput)
		{
		case IFX_INCOMING:
		case IFX_DIFFUSE:
		case IFX_CONSTANT:
		case IFX_TEXTURE:
			m_eAInterpSrc = eInput;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetAlphaBlendFunc(IFXenum eFunc)
{
	IFXRESULT rc = IFX_OK;

	if(m_eABlendFunc != eFunc)
	{
		switch(eFunc)
		{
		case IFX_SELECT_ARG0:
		case IFX_MODULATE:
		case IFX_MODULATE2X:
		case IFX_MODULATE4X:
		case IFX_ADD:
		case IFX_ADDSIGNED:
		case IFX_ADDSIGNED2X:
		case IFX_INTERPOLATE:
		case IFX_DOTPRODUCT3:
			m_eABlendFunc = eFunc;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetConstantColor(const IFXVector4& vColor)
{
	m_vConstantColor = vColor;

	return IFX_OK;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetTexCoordGen(IFXenum eGenMode)
{
	IFXRESULT rc = IFX_OK;

	if(m_eTexCoordGen != eGenMode)
	{
		switch(eGenMode)
		{
		case IFX_NONE:
		case IFX_TEXGEN_REFLECTION_SPHERE:
		case IFX_TEXGEN_VIEWPOSITION:
		case IFX_TEXGEN_VIEWNORMAL:
		case IFX_TEXGEN_VIEWREFLECTION:
		case IFX_TEXGEN_WORLDPOSITION:
		case IFX_TEXGEN_WORLDNORMAL:
		case IFX_TEXGEN_WORLDREFLECTION:
		case IFX_TEXGEN_LOCALPOSITION:
		case IFX_TEXGEN_LOCALNORMAL:
		case IFX_TEXGEN_LOCALREFLECTION:
			m_eTexCoordGen = eGenMode;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetTextureId(U32 uTexId)
{
	IFXRESULT rc = IFX_OK;

	m_uTexId = uTexId;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetTextureTransform(const IFXMatrix4x4& mTexture)
{
	IFXRESULT rc = IFX_OK;

	m_mTexMatrix = mTexture;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetTexRepeatU(BOOL bEnabled)
{
	IFXRESULT rc = IFX_OK;

	m_bTexRepeatU = bEnabled;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetTexRepeatV(BOOL bEnabled)
{
	IFXRESULT rc = IFX_OK;

	m_bTexRepeatV = bEnabled;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetTexRepeatW(BOOL bEnabled)
{
	IFXRESULT rc = IFX_OK;

	m_bTexRepeatW = bEnabled;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderTexUnit::SetTextureCoordinateSet(I32 iTexCoordSet)
{
	IFXRESULT rc = IFX_OK;

	if(iTexCoordSet < -1 || iTexCoordSet >= IFX_MAX_TEXUNITS)
	{
		rc = IFX_E_INVALID_RANGE;
	}

	if(IFXSUCCESS(rc))
	{
		if(m_iTexCoordSet != iTexCoordSet)
		{
			m_iTexCoordSet = iTexCoordSet;
		}
	}

	return rc;
}

IFXINLINE IFXenum IFXRenderTexUnit::GetRGBInput0() const
{
	return m_eRGBInput0;
}

IFXINLINE IFXenum IFXRenderTexUnit::GetRGBInput1() const
{
	return m_eRGBInput1;
}

IFXINLINE IFXenum IFXRenderTexUnit::GetRGBInterpolatorSource() const
{
	return m_eRGBInterpSrc;
}

IFXINLINE IFXenum IFXRenderTexUnit::GetRGBBlendFunc() const
{
	return m_eRGBBlendFunc;
}

IFXINLINE IFXenum IFXRenderTexUnit::GetAlphaInput0() const
{
	return m_eAInput0;
}

IFXINLINE IFXenum IFXRenderTexUnit::GetAlphaInput1() const
{
	return m_eAInput1;
}

IFXINLINE IFXenum IFXRenderTexUnit::GetAlphaInterpolatorSource() const
{
	return m_eAInterpSrc;
}

IFXINLINE IFXenum IFXRenderTexUnit::GetAlphaBlendFunc() const
{
	return m_eABlendFunc;
}

IFXINLINE const IFXVector4& IFXRenderTexUnit::GetConstantColor() const
{
	return m_vConstantColor;
}

IFXINLINE IFXenum IFXRenderTexUnit::GetTexCoordGen() const
{
	return m_eTexCoordGen;
}

IFXINLINE U32 IFXRenderTexUnit::GetTextureId() const
{
	return m_uTexId;
}

IFXINLINE BOOL IFXRenderTexUnit::GetTexRepeatU() const
{
	return m_bTexRepeatU;
}

IFXINLINE BOOL IFXRenderTexUnit::GetTexRepeatV() const
{
	return m_bTexRepeatV;
}

IFXINLINE BOOL IFXRenderTexUnit::GetTexRepeatW() const
{
	return m_bTexRepeatW;
}

IFXINLINE const IFXMatrix4x4& IFXRenderTexUnit::GetTextureTransform() const
{
	return m_mTexMatrix;
}

IFXINLINE I32 IFXRenderTexUnit::GetTextureCoordinateSet() const
{
	return m_iTexCoordSet;
}

#endif
