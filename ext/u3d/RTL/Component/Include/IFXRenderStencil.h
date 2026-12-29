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
// IFXRenderStencil.h
// DO NOT INCLUDE THIS DIRECTLY!!!!!
// This is included with IFXRender.h
#ifndef IFX_RENDER_STENCIL_H
#define IFX_RENDER_STENCIL_H

class IFXRenderStencil
{
public:

	IFXRenderStencil();
	virtual ~IFXRenderStencil();

	IFXRESULT IFXAPI SetFailureOp(IFXenum eOp);

	IFXRESULT IFXAPI SetZFailureOp(IFXenum eOp);

	IFXRESULT IFXAPI SetPassOp(IFXenum eOp);

	IFXRESULT IFXAPI SetStencilFunc(IFXenum eFunc);

	IFXRESULT IFXAPI SetTestMask(U32 uMask);

	IFXRESULT IFXAPI SetWriteMask(U32 uMask);

	IFXRESULT IFXAPI SetReference(U32 uRef);

	IFXenum IFXAPI GetFailureOp() const;

	IFXenum IFXAPI GetZFailureOp() const;

	IFXenum IFXAPI GetPassOp() const;

	IFXenum IFXAPI GetStencilFunc() const;

	U32 IFXAPI GetTestMask() const;

	U32 IFXAPI GetWriteMask() const;

	U32 IFXAPI GetReference() const;

	void IFXAPI InitData();

protected:
	IFXenum	m_eFailOp;
	IFXenum	m_eZFailOp;
	IFXenum	m_ePassOp;
	IFXenum	m_eFunc;
	U32		m_uTestMask;
	U32		m_uWriteMask;
	U32		m_uRef;
};

IFXINLINE IFXRenderStencil::IFXRenderStencil()
{
	InitData();
}

IFXINLINE IFXRenderStencil::~IFXRenderStencil()
{

}

IFXINLINE void IFXRenderStencil::InitData()
{
	m_eFailOp = IFX_KEEP;
	m_eZFailOp = IFX_KEEP;
	m_ePassOp = IFX_KEEP;
	m_eFunc = IFX_ALWAYS;
	m_uRef = 0;
	m_uTestMask = 0xffffffff;
	m_uWriteMask = 0xffffffff;
}

IFXINLINE IFXRESULT IFXRenderStencil::SetFailureOp(IFXenum eOp)
{
	IFXRESULT rc = IFX_OK;

	if(m_eFailOp != eOp)
	{
		switch(eOp)
		{
		case IFX_KEEP:
		case IFX_ZERO:
		case IFX_REPLACE:
		case IFX_INCR:
		case IFX_DECR:
		case IFX_INVERT:
		case IFX_STENCIL:
			m_eFailOp = eOp;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderStencil::SetZFailureOp(IFXenum eOp)
{
	IFXRESULT rc = IFX_OK;

	if(m_eZFailOp != eOp)
	{
		switch(eOp)
		{
		case IFX_KEEP:
		case IFX_ZERO:
		case IFX_REPLACE:
		case IFX_INCR:
		case IFX_DECR:
		case IFX_INVERT:
		case IFX_STENCIL:
			m_eZFailOp = eOp;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderStencil::SetPassOp(IFXenum eOp)
{
	IFXRESULT rc = IFX_OK;

	if(m_ePassOp != eOp)
	{
		switch(eOp)
		{
		case IFX_KEEP:
		case IFX_ZERO:
		case IFX_REPLACE:
		case IFX_INCR:
		case IFX_DECR:
		case IFX_INVERT:
		case IFX_STENCIL:
			m_ePassOp = eOp;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderStencil::SetStencilFunc(IFXenum eFunc)
{
	IFXRESULT rc = IFX_OK;

	if(m_eFunc != eFunc)
	{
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
			m_eFunc = eFunc;
			break;
		default:
			rc = IFX_E_INVALID_RANGE;
			break;
		}
	}

	return rc;
}

IFXINLINE IFXRESULT IFXRenderStencil::SetTestMask(U32 uMask)
{
	IFXRESULT rc = IFX_OK;

	m_uTestMask = uMask;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderStencil::SetWriteMask(U32 uMask)
{
	IFXRESULT rc = IFX_OK;

	m_uWriteMask = uMask;

	return rc;
}

IFXINLINE IFXRESULT IFXRenderStencil::SetReference(U32 uRef)
{
	IFXRESULT rc = IFX_OK;

	m_uRef = uRef;

	return rc;
}

IFXINLINE IFXenum IFXRenderStencil::GetFailureOp() const
{
	return m_eFailOp;
}

IFXINLINE IFXenum IFXRenderStencil::GetZFailureOp() const
{
	return m_eZFailOp;
}

IFXINLINE IFXenum IFXRenderStencil::GetPassOp() const
{
	return m_ePassOp;
}

IFXINLINE IFXenum IFXRenderStencil::GetStencilFunc() const
{
	return m_eFunc;
}

IFXINLINE U32 IFXRenderStencil::GetTestMask() const
{
	return m_uTestMask;
}

IFXINLINE U32 IFXRenderStencil::GetWriteMask() const
{
	return m_uWriteMask;
}

IFXINLINE U32 IFXRenderStencil::GetReference() const
{
	return m_uRef;
}

#endif
