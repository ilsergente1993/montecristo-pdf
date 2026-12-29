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

#ifndef __IFXVoidStar_h__
#define __IFXVoidStar_h__

#include "IFXMemory.h"

#include <stdint.h>

class IFXBaseVoidHolder
	{
	public:
		intptr_t	GetClassID(void) const			{ return m_classid; };
		intptr_t	GetPointerClassID(void) const	{ return m_pointerclassid; };
		void	*GetRawPointer(void)			{ return m_rawptr; };

virtual	IFXBaseVoidHolder *Clone(void *newptr=NULL)=0;
virtual	IFXBaseVoidHolder *SubClone(U32 offset=0)=0;
	virtual ~IFXBaseVoidHolder() {}

		void	SetPointerClassID(intptr_t set)		{ m_pointerclassid=set; };

	protected:
		void	SetClassID(intptr_t set)			{ m_classid=set; };
		void	SetRawPointer(void *set)		{ m_rawptr=set; };

	private:
		intptr_t	m_classid;
		intptr_t	m_pointerclassid;
		void	*m_rawptr;
	};

template<class T> class IFXVoidHolder: public IFXBaseVoidHolder
	{
	public:
				IFXVoidHolder(T *initval)
					{
					SetClassID(GetStaticID());
					SetRawPointer((void *)initval);
					m_tptr=initval;
					};

		T		*GetValue(void)		{ return m_tptr; };
static	intptr_t	GetStaticID(void)	{ return (intptr_t)&m_staticvalue; };

virtual	IFXBaseVoidHolder *Clone(void *newptr=NULL)
					{
					IFXBaseVoidHolder *clone;
					if(newptr)
						clone=new IFXVoidHolder<T>((T *)newptr);
					else
						clone=new IFXVoidHolder<T>(m_tptr);

					clone->SetPointerClassID(GetPointerClassID());
					return clone;
					};

virtual	IFXBaseVoidHolder *SubClone(U32 offset=0)
					{
					U8 *offsem_tptr=(U8 *)m_tptr;
					offsem_tptr+=offset;
					IFXBaseVoidHolder *clone=
										new IFXVoidHolder<T>((T *)offsem_tptr);

					clone->SetPointerClassID(GetPointerClassID());
					return clone;
					};

	private:
static	char	m_staticvalue;
		T		*m_tptr;
	};

class IFXVoidStar
	{
	public:

				IFXVoidStar(long ignored=0)
					{
					IFXASSERT(ignored==0);
					m_holder=NULL;
					};

				IFXVoidStar(const IFXVoidStar &vs)
					{
					m_holder=NULL;
					operator=(vs);
					};

				template<class T>
				IFXVoidStar(T *m_tptr)
					{
					m_holder=NULL;
					operator=(m_tptr);
					}

virtual			~IFXVoidStar(void)
					{
					if(m_holder)
						delete m_holder;
					};

		void	operator=(long ignored)
					{
					IFXASSERT(ignored==0);
					if(m_holder)
						delete m_holder;
					m_holder=NULL;
					}

		void	operator=(const IFXVoidStar &vs)
					{
					IFXASSERT( (!m_holder && !vs.m_holder) ||
													m_holder!=vs.m_holder );
					if(m_holder)
						delete m_holder;
					if(vs.m_holder)
						m_holder=vs.m_holder->Clone();
					else
						m_holder=NULL;
					}

				template<class T>
		T		*operator=(T *tptr)
					{
					if(m_holder)
						delete m_holder;
					if(!tptr)
						return tptr;

					m_holder=new IFXVoidHolder<T>(tptr);
					m_holder->SetPointerClassID(
										IFXVoidHolder<T *>::GetStaticID());
					return tptr;
					}

		void	*GetRawPointer(void)
					{
					if(!m_holder)
						return NULL;

					return m_holder->GetRawPointer();
					}

				template<class T>

				operator T*(void)
					{
					T *pointer=NULL;
					CopyPointerTo(&pointer);
					return pointer;
					}

				template<class T>
		IFXRESULT CopyPointerTo(T **tptr) const
					{
					intptr_t voidT=IFXVoidHolder<void>::GetStaticID();
					intptr_t staticT=IFXVoidHolder<T>::GetStaticID();
					if(!m_holder)
						{
						return IFX_E_NOT_INITIALIZED;
						}
					if(staticT==voidT || m_holder->GetClassID()==voidT)
						{

						*tptr=(T *)((IFXVoidHolder<T> *)m_holder)->GetValue();
						return IFX_OK;
						}
					else if(m_holder->GetClassID() == staticT)
						{
						*tptr=((IFXVoidHolder<T> *)m_holder)->GetValue();
						return IFX_OK;
						}
					else
						{
						return IFX_E_INVALID_POINTER;
						}
					}

		bool	IsPointerToTypeOf(const IFXVoidStar &vs)
					{
					if(!m_holder && !vs.m_holder)
						return true;
					if(!m_holder || !vs.m_holder)
						return false;
					intptr_t m_classid=m_holder->GetClassID();
					intptr_t m_pointerclassid=vs.m_holder->GetPointerClassID();
					return (m_classid && m_classid==m_pointerclassid);
					}

		void	*Malloc(U32 size)
					{
					if(!m_holder)
						return NULL;

					IFXBaseVoidHolder *old_holder=m_holder;

					void *buffer=IFXAllocate(size);
					m_holder=old_holder->Clone(buffer);

					delete old_holder;

					return buffer;
					}

		IFXVoidStar	GetOffsetElement(U32 offset)
					{
					IFXVoidStar indexed;
					indexed.m_holder=m_holder->SubClone(offset);
					return indexed;
					}

	private:
		IFXBaseVoidHolder	*m_holder;
	};

template<class T> char IFXVoidHolder<T>::m_staticvalue=0;

typedef IFXVoidStar IFXVariant;

#endif
