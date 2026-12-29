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
// IFXInterleavedData.h
#ifndef IFX_INTERLEAVED_DATA_H
#define IFX_INTERLEAVED_DATA_H

#include "IFXUnknown.h"
#include "IFXIterators.h"

IFXDEFINE_GUID(IID_IFXInterleavedData,
0x28d9d676, 0x9ad, 0x4415, 0x80, 0x7, 0xf8, 0x5e, 0xc5, 0xc6, 0x65, 0xc);

class IFXInterleavedData : virtual public IFXUnknown
{
public:

  virtual IFXRESULT IFXAPI Allocate(  U32 uNumVectors,
                U32* puVectorSizes,
                U32 uNumVertices)=0;

  virtual IFXRESULT IFXAPI GetVectorIter(U32 uVectorNum, IFXIterator& iter)=0;

  virtual IFXRESULT IFXAPI GetVertexIter(IFXIterator& iter)=0;

  virtual U32 IFXAPI GetVersionWord(U32 uVectorNum)=0;

  virtual U32 IFXAPI UpdateVersionWord(U32 uVectorNum)=0;

  virtual U8* IFXAPI GetDataPtr()=0;

  virtual U32 IFXAPI GetNumVertices() const= 0;

  virtual IFXRESULT IFXAPI GetInfo( U32& uNumVectors,
                U32* puVectorSizes,
                U32& uNumVertices)=0;

  virtual U32 IFXAPI GetStride() const=0;

  virtual IFXRESULT IFXAPI CopyData(  IFXInterleavedData &rSrcData,
                    U32 uStartVertex, U32 uNumVertices)=0;

  virtual U32 IFXAPI GetId() const=0;

  virtual U32 IFXAPI GetTimeStamp() const=0;

virtual U32 IFXAPI SetTimeStamp(U32 uTimeStamp)=0;

protected:
  IFXInterleavedData() {}
  virtual ~IFXInterleavedData() {}
};

 typedef IFXSmartPtr<IFXInterleavedData> IFXInterleavedDataPtr;

#define IFX_CACHE_BLOCK_SIZE  32

#endif
