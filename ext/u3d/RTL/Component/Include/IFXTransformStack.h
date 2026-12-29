//***************************************************************************
//
//  Copyright (c) 1999 - 2006 Intel Corporation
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

#ifndef IFXTRANSFORMSTACK_H
#define IFXTRANSFORMSTACK_H

#include "IFXTransform.h"
#include "IFXMemory.h"

class IFXTransformStack
{
public:

	IFXTransformStack(int initial_size=16)
	{
		m_current=0;
		m_filled=0;
		m_allocated=0;
		m_stack=NULL;
		Resize(initial_size);
	};

	~IFXTransformStack(void)
	{
		if(m_stack)
			IFXDeallocate(m_stack);
	};

	IFXTransform  &GetCurrent(void)   { return m_stack[m_current]; };

	IFXTransform  &GetCurrentConst(void) const
	{ return m_stack[m_current]; };

	int       GetLevel(void) const  { return m_current; };

	void      Push(void);

	bool      Pop(void);

private:
	IFXTransform  &GetTransform(int level);
	void      Resize(long needed);

	IFXTransform  *m_stack;
	int       m_current;
	int       m_filled;
	int       m_allocated;
};

IFXINLINE void IFXTransformStack::Push(void)
{

	m_current++;
	Resize(m_current+1);

	m_stack[m_current]=m_stack[m_current-1];
}

IFXINLINE bool IFXTransformStack::Pop(void)
{
	if(m_current<1)
		return false;

	m_current--;
	return true;
}

IFXINLINE IFXTransform &IFXTransformStack::GetTransform(int level)
{

	if(level<0 || level>m_filled-1)
		level=0;

	return m_stack[level];
}

IFXINLINE void IFXTransformStack::Resize(long needed)
{
	if(m_allocated<needed)
	{
		m_allocated*=2;

		if(m_allocated<needed)
			m_allocated=needed;

		m_stack=(IFXTransform *)IFXReallocate(m_stack,
			m_allocated*sizeof(IFXTransform));
	}

	if(m_filled<needed)
		m_filled=needed;
}

#endif
