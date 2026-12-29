//***************************************************************************
//
//  Copyright (c) 2002 - 2006 Intel Corporation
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

#ifndef IFXAUTORELEASE_H
#define IFXAUTORELEASE_H

#include "IFXDebug.h"

template<class T>
class IFXAutoRelease
{
public:
  IFXAutoRelease(T*& rpPtr);
  ~IFXAutoRelease();

private:
  T** m_ppPtr;
};

template<class T>
inline IFXAutoRelease<T>::IFXAutoRelease(T*& rpPtr)
{
  m_ppPtr = &rpPtr;
  IFXASSERT(m_ppPtr);
  *m_ppPtr = NULL;
}

template< class T>
inline IFXAutoRelease< T>::~IFXAutoRelease()
{
  IFXASSERT(m_ppPtr);
  T* pPtr = *m_ppPtr;
  if(pPtr) {
    pPtr->Release();
    *m_ppPtr = NULL;
  }
}

#define IFXDECLARELOCAL(type,name) \
type* name; \
IFXAutoRelease<type> ar##name(name)

#define IFXDECLAREMEMBER(type,name) \
type* name; \
IFXAutoRelease<type> ar##name

#define IFXDEFINEMEMBER(name) \
ar##name(name)

#endif
