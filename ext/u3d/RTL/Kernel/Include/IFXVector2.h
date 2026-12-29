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

#ifndef IFXVector2_h
#define IFXVector2_h

#include "IFXDebug.h"
#include "IFXDataTypes.h"
#include "math.h"

class IFXVector2
{
  public:

          IFXVector2(void)        { }

          IFXVector2(F32 x,F32 y)     { Set(x,y); }

          IFXVector2(const float *floats) { operator=(floats); }

          IFXVector2(const IFXVector2 &operand)
                          { operator=(operand); }

    void    Reset(void);

    void    Set(F32 u, F32 v);

    IFXVector2  &operator=(const float *floats);

    IFXVector2  &operator=(const IFXVector2 &operand);

    bool    operator==(const IFXVector2 &operand) const;

    bool    IsApproximately(const IFXVector2 &operand,F32 margin) const;

    F32     *Raw(void)            { return m_value; };

const F32     *RawConst(void) const     { return m_value; };

    F32     &operator[](const int n)
          { IFXASSERT(n < 2);
            return m_value[n]; };

    F32     operator[](const int n) const
          { IFXASSERT(n < 2);
            return m_value[n]; };

    F32&    Value(U32 index);

    F32     Value(U32 index) const;

    F32&    X(void);

    F32&    Y(void);

    F32     X(void) const;

    F32     Y(void) const;

    F32&    U(void);

    F32&    V(void);

    F32     U(void) const;

    F32     V(void) const;

    IFXVector2  &Add(const IFXVector2 &operand);

    IFXVector2  &Add(const IFXVector2 &left, const IFXVector2 &right);

    IFXVector2  &Subtract(const IFXVector2 &operand);

    IFXVector2  &Subtract(const IFXVector2 &left, const IFXVector2 &right);

    IFXVector2  &Multiply(const IFXVector2 &operand);

    IFXVector2  &Multiply(const IFXVector2 &left, const IFXVector2 &right);

    IFXVector2  &Divide(const IFXVector2 &operand);

    IFXVector2  &Divide(const IFXVector2 &left, const IFXVector2 &right);

    IFXVector2  &Scale(F32 scalar);

    IFXVector2  &Rescale(F32 magnitude);

    IFXVector2  &Invert(void);

    F32     DotProduct(const IFXVector2 &operand);

static  F32     DotProduct(const IFXVector2 &left, const IFXVector2 &right);

    IFXVector2  &Normalize(void);

    F32     CalcMagnitude(void);

    F32     CalcMagnitudeSquared(void);

private:
    F32     m_value[2];
};

IFXINLINE void IFXVector2::Set(F32 u, F32 v)
{
  m_value[0] = u;
  m_value[1] = v;
}

IFXINLINE F32& IFXVector2::X()
{
  return m_value[0];
}

IFXINLINE F32 IFXVector2::X() const
{
  return m_value[0];
}

IFXINLINE F32& IFXVector2::Y()
{
  return m_value[1];
}

IFXINLINE F32 IFXVector2::Y() const
{
  return m_value[1];
}

IFXINLINE F32& IFXVector2::U()
{
  return m_value[0];
}

IFXINLINE F32 IFXVector2::U() const
{
  return m_value[0];
}

IFXINLINE F32& IFXVector2::V()
{
  return m_value[1];
}

IFXINLINE F32 IFXVector2::V() const
{
  return m_value[1];
}

IFXINLINE F32& IFXVector2::Value(U32 index)
{
  IFXASSERT(index < 2);
  return m_value[index];
}

IFXINLINE F32 IFXVector2::Value(U32 index) const
{
  IFXASSERT(index < 2);
  return m_value[index];
}

IFXINLINE void IFXVector2::Reset(void)
{
  m_value[0]=0.0f;
  m_value[1]=0.0f;
}

IFXINLINE IFXVector2 &IFXVector2::operator=(const float *floats)
{

  m_value[0]=floats[0];
  m_value[1]=floats[1];

  return *this;
}

IFXINLINE IFXVector2 &IFXVector2::operator=(const IFXVector2 &operand)
{
  m_value[0]=operand.m_value[0];
  m_value[1]=operand.m_value[1];

  return *this;
}

IFXINLINE bool IFXVector2::operator==(const IFXVector2 &operand) const
{

  if( m_value[0] != operand.m_value[0]
    || m_value[1] != operand.m_value[1] )
      return false;

    return true;
}

IFXINLINE bool IFXVector2::IsApproximately(const IFXVector2 &operand,
                          F32 margin) const
{
  if( fabs(m_value[0]-operand.m_value[0])<margin &&
    fabs(m_value[1]-operand.m_value[1])<margin)
    return true;

  return false;
}

IFXINLINE IFXVector2 &IFXVector2::Add(const IFXVector2 &operand)
{
  m_value[0]+=operand.m_value[0];
  m_value[1]+=operand.m_value[1];

  return *this;
}

IFXINLINE IFXVector2 &IFXVector2::Add(const IFXVector2 &left,
                          const IFXVector2 &right)
{
  m_value[0]=left.m_value[0]+right.m_value[0];
  m_value[1]=left.m_value[1]+right.m_value[1];

  return *this;
}

IFXINLINE IFXVector2 &IFXVector2::Subtract(const IFXVector2 &operand)
{
  m_value[0]-=operand.m_value[0];
  m_value[1]-=operand.m_value[1];

  return *this;
}

IFXINLINE IFXVector2 &IFXVector2::Subtract(const IFXVector2 &left,
                          const IFXVector2 &right)
{
  m_value[0]=left.m_value[0]-right.m_value[0];
  m_value[1]=left.m_value[1]-right.m_value[1];

  return *this;
}

IFXINLINE IFXVector2 &IFXVector2::Multiply(const IFXVector2 &operand)
{
  m_value[0]*=operand.m_value[0];
  m_value[1]*=operand.m_value[1];

  return *this;
}

IFXINLINE IFXVector2 &IFXVector2::Multiply(const IFXVector2 &left,
                          const IFXVector2 &right)
{
  m_value[0]=left.m_value[0]*right.m_value[0];
  m_value[1]=left.m_value[1]*right.m_value[1];

  return *this;
}

IFXINLINE IFXVector2 &IFXVector2::Divide(const IFXVector2 &operand)
{
  IFXASSERT(operand.m_value[0] != 0.0f);
  IFXASSERT(operand.m_value[1] != 0.0f);

  m_value[0]/=operand.m_value[0];
  m_value[1]/=operand.m_value[1];

  return *this;
}

IFXINLINE IFXVector2 &IFXVector2::Divide(const IFXVector2 &left,
                          const IFXVector2 &right)
{
  IFXASSERT(right.m_value[0] != 0.0f);
  IFXASSERT(right.m_value[1] != 0.0f);

  m_value[0]=left.m_value[0]/right.m_value[0];
  m_value[1]=left.m_value[1]/right.m_value[1];

  return *this;
}

IFXINLINE F32 IFXVector2::DotProduct(const IFXVector2 &left,
                        const IFXVector2 &right)
{
  return  left.m_value[0]*right.m_value[0]+
      left.m_value[1]*right.m_value[1];
}

IFXINLINE F32 IFXVector2::DotProduct(const IFXVector2 &operand)
{
  return  m_value[0]*operand.m_value[0]+
      m_value[1]*operand.m_value[1];
}

IFXINLINE IFXVector2 &IFXVector2::Scale(F32 scalar)
{
  m_value[0]*=scalar;
  m_value[1]*=scalar;

  return *this;
}

IFXINLINE IFXVector2 &IFXVector2::Invert(void)
{
  m_value[0]= -m_value[0];
  m_value[1]= -m_value[1];

  return *this;
}

IFXINLINE F32 IFXVector2::CalcMagnitude(void)
{
#if 0
  return ifxFastMagnitude(m_value);
#else

  return (float)sqrt(m_value[0]*m_value[0]+m_value[1]*m_value[1]);
#endif
}

IFXINLINE F32 IFXVector2::CalcMagnitudeSquared(void)
{
  return m_value[0]*m_value[0]+m_value[1]*m_value[1];
}

IFXINLINE IFXVector2 &IFXVector2::Normalize(void)
{
  return Scale(1.0f/CalcMagnitude());
}

IFXINLINE IFXVector2 &IFXVector2::Rescale(F32 magnitude)
{
  return Scale(magnitude/CalcMagnitude());
}

#endif
