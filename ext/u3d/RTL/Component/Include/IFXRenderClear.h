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
// IFXRenderClear.h
// DO NOT INCLUDE THIS DIRECTLY!!!!!
// This is included with IFXRender.h
#ifndef IFX_RENDER_CLEAR_H
#define IFX_RENDER_CLEAR_H

IFXDEFINE_GUID(IID_IFXRenderClear,
0xbdf04286, 0x3fc3, 0x4fcd, 0x8b, 0x4d, 0x2c, 0x45, 0xca, 0x4d, 0xe8, 0x1c);

class IFXRenderClear
{
public:

	IFXRenderClear();
	virtual ~IFXRenderClear();

	IFXRESULT IFXAPI SetColorCleared(BOOL bClear);

	IFXRESULT IFXAPI SetDepthCleared(BOOL bClear);

	IFXRESULT IFXAPI SetStencilCleared(BOOL bClear);

	IFXRESULT IFXAPI SetColorValue(const IFXVector3& vClearValue);

	IFXRESULT IFXAPI SetDepthValue(F32 fClearValue);

	IFXRESULT IFXAPI SetStencilValue(U32 uClearValue);

	BOOL IFXAPI GetColorCleared() const;

	BOOL IFXAPI GetDepthCleared() const;

	BOOL IFXAPI GetStencilCleared() const;

	const IFXVector3& IFXAPI GetColorValue() const;

	F32 IFXAPI GetDepthValue() const;

	U32 IFXAPI GetStencilValue() const;

	void IFXAPI InitData();

protected:
	IFXVector3	m_vColor;
	F32			m_fDepth;
	U32			m_uStencil;
	IFXenum		m_eClearBuffers;
};

IFXINLINE IFXRenderClear::IFXRenderClear()
{
	InitData();
}

IFXINLINE IFXRenderClear::~IFXRenderClear()
{

}

IFXINLINE void IFXRenderClear::InitData()
{
	m_eClearBuffers = IFX_COLOR_BUFFER | IFX_DEPTH_BUFFER | IFX_STENCIL_BUFFER;
	m_vColor.Set(0,0,0);
	m_fDepth = 1.0f;
	m_uStencil = 0;
}

IFXINLINE IFXRESULT IFXRenderClear::SetColorCleared(BOOL bClear)
{
	IFXRESULT rc = IFX_OK;

	if(bClear)
	{
		m_eClearBuffers |= IFX_COLOR_BUFFER;
	}
	else
	{
		m_eClearBuffers &= ~IFX_COLOR_BUFFER;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderClear::SetDepthCleared(BOOL bClear)
{
	IFXRESULT rc = IFX_OK;

	if(bClear)
	{
		m_eClearBuffers |= IFX_DEPTH_BUFFER;
	}
	else
	{
		m_eClearBuffers &= ~IFX_DEPTH_BUFFER;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderClear::SetStencilCleared(BOOL bClear)
{
	IFXRESULT rc = IFX_OK;

	if(bClear)
	{
		m_eClearBuffers |= IFX_STENCIL_BUFFER;
	}
	else
	{
		m_eClearBuffers &= ~IFX_STENCIL_BUFFER;
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderClear::SetColorValue(const IFXVector3& vClearValue)
{
	IFXRESULT rc = IFX_OK;

	m_vColor = vClearValue;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderClear::SetDepthValue(F32 fClearValue)
{
	IFXRESULT rc = IFX_OK;

	m_fDepth = fClearValue;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderClear::SetStencilValue(U32 uClearValue)
{
	IFXRESULT rc = IFX_OK;

	m_uStencil = uClearValue;

	return rc;
}

IFXINLINE BOOL IFXRenderClear::GetColorCleared() const
{
	return 0 != (m_eClearBuffers & IFX_COLOR_BUFFER);
}

IFXINLINE BOOL IFXRenderClear::GetDepthCleared() const
{
	return 0 != (m_eClearBuffers & IFX_DEPTH_BUFFER);
}

IFXINLINE BOOL IFXRenderClear::GetStencilCleared() const
{
	return 0 != (m_eClearBuffers & IFX_STENCIL_BUFFER);
}

IFXINLINE const IFXVector3& IFXRenderClear::GetColorValue() const
{
	return m_vColor;
}

IFXINLINE F32 IFXRenderClear::GetDepthValue() const
{
	return m_fDepth;
}

IFXINLINE U32 IFXRenderClear::GetStencilValue() const
{
	return m_uStencil;
}

#endif
