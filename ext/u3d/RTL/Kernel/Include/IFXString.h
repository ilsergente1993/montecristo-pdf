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

#ifndef IFXSTRING_H
#define IFXSTRING_H

#include <stdarg.h>

#include "IFXDataTypes.h"
#include "IFXResult.h"

#ifdef _MSC_VER
#pragma warning( disable : 4514 )
#endif

enum MIB_enum
{
  MIB_UTF8 = 106
};

class IFXString
{
public:
  IFXString(void);

  IFXString(const IFXString& operand);

  IFXString(const IFXString* operand);

  IFXString(const char* operand);

  IFXString(const U8* operand);

  IFXString(const IFXCHAR* operand);

  IFXString(U32 size);

  virtual ~IFXString(void);

  operator const IFXCHAR* (void) const;
  operator const U8* (void) const;

  IFXRESULT Clear();

  U32 Length(void) const;

  U32 LengthU8(void) const;

  IFXRESULT GetLengthU8(U32* pLength);

  BOOL IsEmpty();

  IFXRESULT Assign(const IFXString* pSource);

  IFXRESULT Assign(const U8* pSource);

  IFXRESULT Assign(const IFXCHAR* pSource);

  IFXString& operator=(const IFXString& operand);

  IFXString& operator=(const U8* operand);

  IFXString& operator=(const IFXCHAR* operand);

  I32 Compare(const IFXString& operand) const;

  I32 Compare(IFXString* pSource) const;

  I32 Compare(const IFXCHAR* pSource) const;

  I32 CompareNoCase(const IFXString* pSource)  const;

  I32 CompareNoCase(const IFXCHAR* pSource)  const;

  BOOL  operator==(const IFXString& operand) const;

  BOOL  operator==(const IFXCHAR* operand) const;

  BOOL  operator!=(const IFXString& operand) const;

  BOOL  operator!=(const IFXCHAR* operand) const;

  void  ForceUppercase();

  void  ForceLowercase();

  IFXRESULT MakeLower();

  IFXRESULT MakeUpper();

  const IFXCHAR* Raw() const;

  IFXRESULT ConvertToRawU8(U8* pString, U32 destSize);

  IFXRESULT Substring(IFXString* pDest, U32 uStart, U32 uEnd) const;

  IFXRESULT Substring(IFXCHAR* pDest, U32 uDestSize, U32 uStart, U32 uEnd) const;

  IFXRESULT FindSubstring(IFXString* pKey, U32* pStartIndex) const;

  IFXRESULT FindSubstring(U8* pKey, U32* pStartIndex) const;

  IFXRESULT FindSubstring(const IFXCHAR* pKey, U32* pStartIndex) const;

  U32 ByteCount() const;

  U8 GetByte(U32 i) const;

  IFXRESULT SetAt(U32 uIndex, IFXCHAR* pChar);
  IFXRESULT GetAt(U32 uIndex, IFXCHAR* pChar);

  IFXRESULT IsDigit(U32 uIndex);

  IFXRESULT ToString(U32 uValue, I8 iRadix);
  IFXRESULT ToValue(U32* pValue, I8 iRadix);

  IFXRESULT Concatenate(const IFXString& pSource);

  IFXRESULT Concatenate(const IFXString* pSource);

  IFXRESULT Concatenate(const IFXCHAR* pSource);

  IFXRESULT Concatenate(const U8* pSource);

  IFXString& operator+=( const IFXString& rString );

  IFXString& operator+=( const U8* rString );

  IFXString& operator+=( const IFXCHAR* rString );

  IFXString operator+( const IFXString& rString ) const;
  IFXString operator+( const U8* rString ) const;
  IFXString operator+( const IFXCHAR* rString ) const;

  IFXString &VSPrintf(const IFXCHAR* fmt,va_list ap);

  U32 Match(const IFXCHAR *wildcard, U32 icase);

private:
  IFXCHAR*  m_Buffer;
  U32     m_BufferLength;
  void  NewBuffer(U32 size);
  void  DeleteBuffer(void);

};

IFXINLINE const IFXCHAR* IFXString::Raw() const
{
  return m_Buffer;
}

IFXINLINE U32 IFXString::ByteCount() const
{
  return ( Length() * (U32)sizeof(IFXCHAR) );
}

IFXINLINE U8 IFXString::GetByte(U32 i) const
{
  return ((U8 *)m_Buffer)[i];
}

IFXINLINE IFXString::operator const IFXCHAR* () const
{
  return Raw();
}

IFXINLINE IFXString& IFXString::operator=(const IFXCHAR* operand)
{
  Assign(operand);
  return *this;
}

IFXINLINE IFXString& IFXString::operator=(const U8* operand)
{
  Assign(operand);
  return *this;
}

IFXINLINE IFXString& IFXString::operator=(const IFXString& operand)
{
  Assign(&operand);
  return *this;
}

IFXINLINE BOOL IFXString::operator==(const IFXString& operand) const
{
  return 0 == Compare(operand.m_Buffer);
}

IFXINLINE BOOL  IFXString::operator==(const IFXCHAR* operand) const
{
  return 0 == Compare((IFXCHAR*)operand);
}

IFXINLINE BOOL IFXString::operator!=(const IFXString& operand) const
{
  return 0 != Compare(operand.m_Buffer);
}

IFXINLINE BOOL  IFXString::operator!=(const IFXCHAR* operand) const
{
  return 0 != Compare((IFXCHAR*)operand);
}

IFXINLINE I32 IFXString::Compare(const IFXString& operand) const
{
  return Compare(operand.m_Buffer);
}

IFXINLINE I32 IFXString::Compare(IFXString* pSource) const
{
  if(pSource==NULL)
    return 1;

  return Compare(pSource->m_Buffer);
}

IFXINLINE I32 IFXString::CompareNoCase(const IFXString* pSource) const
{
  if(pSource==NULL)
    return 1;

  return CompareNoCase(pSource->m_Buffer);
}

IFXINLINE IFXRESULT IFXString::MakeLower()
{
  ForceLowercase();
  return IFX_OK;
}

IFXINLINE IFXRESULT IFXString::MakeUpper()
{
  ForceUppercase();
  return IFX_OK;
}

IFXINLINE IFXRESULT IFXString::Concatenate(const U8* pSource)
{
  if(pSource==NULL)
    return IFX_E_INVALID_POINTER;

  IFXString TempString(pSource);
  Concatenate(&TempString);

  return IFX_OK;
}

IFXINLINE IFXRESULT IFXString::Concatenate(const IFXString* pSource)
{
  if(pSource==NULL)
    return IFX_E_INVALID_POINTER;

  IFXRESULT ir = Concatenate(pSource->m_Buffer);

  return ir;
}

IFXINLINE IFXRESULT IFXString::Concatenate(const IFXString& pSource)
{
  return Concatenate(&pSource);
}

IFXINLINE IFXString& IFXString::operator+=( const IFXString& rString )
{
  Concatenate(&rString);
  return *this;
}

IFXINLINE IFXString& IFXString::operator+=( const U8* rString )
{
  Concatenate(rString);
  return *this;
}

IFXINLINE IFXString& IFXString::operator+=( const IFXCHAR* rString )
{
  Concatenate(rString);
  return *this;
}

IFXINLINE IFXRESULT IFXString::FindSubstring(U8* pKey, U32* pStartIndex) const
{
  if(pKey==NULL)
    return IFX_E_INVALID_POINTER;

  IFXString tempKey(pKey);
  return FindSubstring(tempKey.m_Buffer, pStartIndex);
}

IFXINLINE IFXRESULT IFXString::FindSubstring(IFXString* pKey, U32* pStartIndex) const
{
  if(pKey==NULL)
    return IFX_E_INVALID_POINTER;

  return FindSubstring(pKey->m_Buffer, pStartIndex);
}

#endif
