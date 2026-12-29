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

#ifndef __IFXAUTOPTR_H__
#define __IFXAUTOPTR_H__

template<class T>
class IFXAutoPtr
{
public:
	IFXAutoPtr();
	IFXAutoPtr(const IFXAutoPtr& );
	~IFXAutoPtr();

	T* operator *();

	operator T*();

	BOOL IsValid();
	BOOL IsNull();
	BOOL operator!();
	BOOL operator==(T* pInPtr);
	BOOL operator!=(T* pInPtr);

	T* Detach();
	IFXAutoPtr& operator=(T* in_pInPtr);
	IFXAutoPtr& operator=(const IFXAutoPtr& in_pInPtr);

private:
	T* m_pPtr;
};

template< class T>
inline IFXAutoPtr< T>::IFXAutoPtr()
{
	m_pPtr = NULL;
}

template< class T>
inline IFXAutoPtr< T >::IFXAutoPtr(const IFXAutoPtr& in_Ptr)
{
	m_pPtr = in_Ptr.m_pPtr;
	T** t = (T**)&(in_Ptr.m_pPtr);
	*t = NULL;
}

template< class T>
inline IFXAutoPtr< T>::~IFXAutoPtr()
{
	IFXDELETE_ARRAY(m_pPtr);
}

template< class T>
inline T* IFXAutoPtr< T>::operator*()
{
	return m_pPtr;
}

template< class T>
inline IFXAutoPtr< T>::operator T*()
{
	return m_pPtr;
}

template< class T>
inline BOOL IFXAutoPtr< T>::IsValid()
{
	return m_pPtr != NULL;
}

template< class T>
inline BOOL IFXAutoPtr< T>::IsNull()
{
	return m_pPtr == NULL;
}

template< class T>
inline BOOL IFXAutoPtr< T>::operator !()
{
	return !m_pPtr;
}

template< class T>
inline T* IFXAutoPtr< T>::Detach()
{
	T* tPtr = m_pPtr;
	m_pPtr = NULL;
	return tPtr;
}

template< class T>
inline IFXAutoPtr< T>& IFXAutoPtr< T>::operator=(T* pInPtr)
{
	if(pInPtr != m_pPtr)
	{
		IFXDELETE_ARRAY(m_pPtr);
		m_pPtr = pInPtr;
	}
	return *this;
}

template< class T>
inline IFXAutoPtr< T>& IFXAutoPtr<T>::operator=(const IFXAutoPtr<T>& pInPtr)
{
	if(&pInPtr != this)
	{
		IFXDELETE_ARRAY(m_pPtr);
		m_pPtr = pInPtr.m_pPtr;
		T** t = &const_cast<T*>(pInPtr.m_pPtr);
		*t = NULL;
	}
	return *this;
}

#endif
