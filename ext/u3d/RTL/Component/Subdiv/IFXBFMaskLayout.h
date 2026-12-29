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
#ifndef IFXBFMASKLAYOUT_DOT_H
#define IFXBFMASKLAYOUT_DOT_H

#include "IFXButterflyMask.h"

class IFXBFMaskLayout
{
public:
   virtual ~IFXBFMaskLayout() {}

   virtual void IFXAPI  SelectMask (F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidPoint) = 0;

};

class IFXBFCornerLayout : public IFXBFMaskLayout
{
public:
    virtual void IFXAPI  SelectMask (F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidPoint);

private:

    IFXVector3  m_pTempVertex[2];
};

void IFXBFCornerLayout::SelectMask(F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidpoint)
{
    IFXASSERT (ppMaskValues[0] && ppMaskValues[1] && ppMaskValues[2]);

    if (!ppMaskValues[8])
    {
        ppMaskValues[8] = (float *) &m_pTempVertex[0];

        pBFMask->ReflectAttributeThroughPointAlongEdge (ppMaskValues[0], ppMaskValues[1], ppMaskValues[8]);
     }

    if (!ppMaskValues[9])
    {
        ppMaskValues[9] = (float *) &m_pTempVertex[1];

        pBFMask->ReflectAttributeThroughPointAlongEdge (ppMaskValues[1], ppMaskValues[0], ppMaskValues[9]);
    }

    pBFMask->Apply4PointMask(ppMaskValues[0], ppMaskValues[1], ppMaskValues[8], ppMaskValues[9], pMidpoint);
}

class IFXBFBoundaryLayout : public IFXBFMaskLayout
{
public:
    virtual void IFXAPI  SelectMask (F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidpoint);
};

void IFXBFBoundaryLayout::SelectMask(F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidpoint)
{
    pBFMask->Apply4PointMask(ppMaskValues[0], ppMaskValues[1], ppMaskValues[8], ppMaskValues[9], pMidpoint);
}

class IFXBFNearBoundaryLayout : public IFXBFMaskLayout
{
public:
    virtual void IFXAPI  SelectMask (F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidPoint);

private:

    IFXVector3 m_tempVector3[4];

};

void IFXBFNearBoundaryLayout::SelectMask(F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidPoint)
{

    if (!ppMaskValues[4])
    {
        ppMaskValues[4] = (float *) &m_tempVector3[0];
        pBFMask->ReflectAttributeThroughEdge(ppMaskValues[0], ppMaskValues[1], ppMaskValues[2], ppMaskValues[4]);
    }
    if (!ppMaskValues[5])
    {
        ppMaskValues[5] = (float *) &m_tempVector3[1];
        pBFMask->ReflectAttributeThroughEdge(ppMaskValues[1], ppMaskValues[0], ppMaskValues[2], ppMaskValues[5]);
    }

    if (!ppMaskValues[6])
    {
        IFXASSERT (ppMaskValues[3]);

        ppMaskValues[6] = (float *) &m_tempVector3[2];
        pBFMask->ReflectAttributeThroughEdge(ppMaskValues[1], ppMaskValues[0], ppMaskValues[3], ppMaskValues[6]);
    }

    if (!ppMaskValues[7])
    {
        IFXASSERT (ppMaskValues[3]);

        ppMaskValues[7] = (float *) &m_tempVector3[2];
        pBFMask->ReflectAttributeThroughEdge(ppMaskValues[0], ppMaskValues[1], ppMaskValues[3], ppMaskValues[7]);
    }

    pBFMask->ApplyButterflyMask(ppMaskValues, pMidPoint);
}

class IFXBFNearBoundaryJustAvgLayout : public IFXBFMaskLayout
{
public:
    virtual void IFXAPI  SelectMask (F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidPoint);

private:

    IFXVector3 m_tempVector3[4];

};

void IFXBFNearBoundaryJustAvgLayout::SelectMask(F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidPoint)
{

    pBFMask->Apply2PointMask(ppMaskValues[0], ppMaskValues[1], pMidPoint);
}

class IFXBFContinuousLayout : public IFXBFMaskLayout
{
public:
    virtual void IFXAPI  SelectMask (F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidPoint);
};

void IFXBFContinuousLayout::SelectMask(F32 **ppMaskValues, IFXButterflyMask *pBFMask, F32 *pMidPoint)
{
    pBFMask->ApplyButterflyMask(ppMaskValues, pMidPoint);
}

#endif
