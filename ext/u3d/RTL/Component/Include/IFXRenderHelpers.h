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
// IFXRenderHelpers.h
// DO NOT INCLUDE THIS DIRECTLY!!!!!
// This is included with IFXRender.h
#ifndef IFX_RENDER_HELPERS_H
#define IFX_RENDER_HELPERS_H

#include "IFXAPI.h"

template<class T> class IFXRectT
{
public:

	IFXRectT()
	{
		IFXRectT<T>(0, 0, 10, 10);
	}

	IFXRectT(T x, T y, T width, T height)
	{
		m_X = x;
		m_Y = y;
		m_Width = width;
		m_Height = height;
	}

	BOOL IFXAPI operator==(const IFXRectT& rcIn) const
	{
		if(m_X != rcIn.m_X)
			return FALSE;
		if(m_Y != rcIn.m_Y)
			return FALSE;
		if(m_Width != rcIn.m_Width)
			return FALSE;
		if(m_Height != rcIn.m_Height)
			return FALSE;

		return TRUE;
	}

	IFXRectT& IFXAPI operator=(const IFXRectT& rcIn)
	{
		m_X = rcIn.m_X;
		m_Y = rcIn.m_Y;
		m_Width = rcIn.m_Width;
		m_Height = rcIn.m_Height;

		return (*this);
	}

	BOOL IFXAPI DoesContain(const IFXRectT& rcIn) const
	{
		if(m_X > rcIn.m_X)
		{
			return FALSE;
		}
		if(m_Y > rcIn.m_Y)
		{
			return FALSE;
		}
		if(Right() < rcIn.Right())
		{
			return FALSE;
		}
		if(Bottom() < rcIn.Bottom())
		{
			return FALSE;
		}

		return TRUE;
	}

	BOOL IFXAPI GetIntersection(IFXRectT& rcIn) const
	{
		if(m_X > rcIn.m_X)
		{
			rcIn.m_Width -= m_X - rcIn.m_X;
			rcIn.m_X = m_X;
		}
		if(Right() < rcIn.Right())
		{
			rcIn.SetRight(Right());
		}
		if(m_Y > rcIn.m_Y)
		{
			rcIn.m_Height -= m_Y - rcIn.m_Y;
			rcIn.m_Y = m_Y;
		}
		if(Bottom() < rcIn.Bottom())
		{
			rcIn.SetBottom(Bottom());
		}

		if(rcIn.m_Width <= 0 || rcIn.m_Height <= 0)
		{
			return FALSE;
		}

		return TRUE;
	}

	void IFXAPI SetBottom(T iBottom)
	{
		m_Height = iBottom - m_Y;
	}

	void IFXAPI SetRight(T iRight)
	{
		m_Width = iRight - m_X;
	}

	void IFXAPI Set(T iX, T iY, T iWidth, T iHeight)
	{
		m_X = iX;
		m_Y = iY;
		m_Width = iWidth;
		m_Height = iHeight;
	}

	T IFXAPI Right() const
	{
		return m_X + m_Width;
	}

	T IFXAPI Bottom() const
	{
		return m_Y + m_Height;
	}

	T m_X;
	T m_Y;
	T m_Width;
	T m_Height;
};

typedef IFXRectT<I32> IFXRect;

typedef IFXRectT<F32> IFXF32Rect;

#endif
